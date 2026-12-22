// The page (index.html): asks for the player's ROM, checks that it is the one the C was made
// from, keeps it in this browser (IndexedDB) and starts the game. Nothing is sent anywhere.
// The options and the savestates are the game's own files, in a folder kept in IndexedDB too.
const GAMES = {
  sonic1: { name: 'Sonic the Hedgehog', size: 524288, args: [],
            sha256: '1b7f6635bd713f37f3c2f44f302b872c2e3c5f56e63637918dad4637146900fd' },
  sonic2: { name: 'Sonic the Hedgehog 2', size: 1048576, args: ['--windowed'],
            sha256: '193bc4064ce0daf27ea9e908ed246d87ec576cc294833badebb590b6ad8e8f6b' },
};
// Not a game: the image the mod "Sonic's sprites" reads, in either of them
const DEFINITIVE = 'definitive';
const DEFINITIVE_SHA256 = 'b79b1e1f5afe10116def2e0f931f9555c04dc578c8cdc3acc703275ce401cc41';
const $ = (selector, from = document) => from.querySelector(selector);
const card = (game) => $(`[data-game=${game}]`);
const say = (text) => { $('#message').textContent = text; };

// ---- The ROMs kept: one store, a ROM for each game and the mod's image
const roms = new Promise((resolve, reject) => {
  const open = indexedDB.open('nativemd-hedge-roms', 1);
  open.onupgradeneeded = () => open.result.createObjectStore('roms');
  open.onsuccess = () => resolve(open.result);
  open.onerror = () => reject(open.error);
});
async function store(mode, what) {
  const request = what((await roms).transaction('roms', mode).objectStore('roms'));
  return new Promise((resolve, reject) => {
    request.onsuccess = () => resolve(request.result);
    request.onerror = () => reject(request.error);
  });
}
const session = {};                      // the ROMs chosen now, if the browser cannot keep them
async function romOf(game) {
  return session[game] ?? await store('readonly', (s) => s.get(game)).catch(() => undefined);
}

async function show(game) {
  const has = Boolean(await romOf(game)), { size } = GAMES[game];
  $('.rom', card(game)).textContent = has ? 'Your ROM is ready.'
    : `Needs your ROM: revision 01, unmodified, ${size.toLocaleString('en')} bytes.`;
  $('.play', card(game)).disabled = !has;
  $('.choose', card(game)).hidden = has;
  $('.forget', card(game)).hidden = !has;
}

async function showDefinitive() {
  const has = Boolean(await romOf(DEFINITIVE));
  $('.rom', card(DEFINITIVE)).textContent = has
    ? 'Ready: Sonic has its sprites in both games. To change it while playing: Esc, Mods, Sonic\u2019s sprites.'
    : 'Optional. With your own copy of this hack by Inferno, Sonic has its sprites in both games.';
  $('.choose', card(DEFINITIVE)).hidden = has;
  $('.forget', card(DEFINITIVE)).hidden = !has;
}
// The mod starts on in the first play after its image is chosen, whatever the options saved before
const fresh = (game) => `definitive-new-${game}`;

async function keep(name, data) {
  session[name] = data;
  await store('readwrite', (s) => s.put(data, name)).catch(() =>
    say('This browser does not keep files for this page: the file is only for this visit.'));
  navigator.storage?.persist?.();
}

async function take(file, wanted) {
  say('');
  // 4 MB: the largest a cartridge had; no need to read more
  const rom = file.size <= 4 << 20 ? await file.arrayBuffer() : new ArrayBuffer(0);
  const digest = new Uint8Array(await crypto.subtle.digest('SHA-256', rom));
  const hex = Array.from(digest, (b) => b.toString(16).padStart(2, '0')).join('');
  const game = Object.keys(GAMES).find((g) => GAMES[g].sha256 === hex);
  if (hex === DEFINITIVE_SHA256) {
    await keep(DEFINITIVE, rom);
    for (const g of Object.keys(GAMES)) localStorage.setItem(fresh(g), '1');
    if (wanted && wanted !== DEFINITIVE) say('That is Sonic 1 Definitive: its sprites are ready, for both games.');
    await showDefinitive();
    return;
  }
  if (!game && wanted === DEFINITIVE) {
    say(`${file.name} is not the image of Sonic 1 Definitive this needs: the 2021 Sonic Hacking Contest's, unmodified.`);
    return;
  }
  if (!game) {
    const which = wanted ? GAMES[wanted].name : 'either game';
    say(`${file.name} is not the ROM of ${which} this needs: revision 01, unmodified, a plain .bin or .md file.`);
    return;
  }
  await keep(game, rom);
  if (wanted && game !== wanted) say(`That is the ROM of ${GAMES[game].name}: it is ready to play.`);
  await show(game);
  $('.play', card(game)).focus();
}

// ---- A game
function script(src) {
  return new Promise((resolve, reject) => {
    const s = document.createElement('script');
    s.src = src;
    s.onload = resolve;
    s.onerror = () => reject(new Error(`${src} did not load`));
    document.head.append(s);
  });
}

async function play(game) {
  const button = $('.play', card(game));
  document.querySelectorAll('button').forEach((b) => { b.disabled = true; });
  button.textContent = 'Loading…';
  const rom = new Uint8Array(await romOf(game)), definitive = await romOf(DEFINITIVE);
  const canvas = $('#canvas'), log = [];
  const failed = (why) => {
    // the game's own last words say more than an abort's
    sessionStorage.setItem('message', `${GAMES[game].name} stopped: ${log.at(-1) ?? why}`);
    location.reload();
  };
  await script(`${game}.js`);
  const module = await window.createGame({
    canvas,
    print: (line) => console.log(line),
    printErr: (line) => { console.warn(line); log.push(line); },
    onAbort: failed,
    onExit: (code) => {                  // Quit game: the files kept, then the page again
      if (code) failed(`error ${code}`);
      else module.FS.syncfs(false, () => location.reload());
    },
  });
  const { FS, IDBFS } = module, folder = `/${game}`, path = `${folder}/${game}.bin`;
  FS.mkdir(folder);
  FS.mount(IDBFS, { autoPersist: true }, folder);
  await new Promise((resolve) => FS.syncfs(true, (error) => { if (error) console.warn(error); resolve(); }));
  $('#home').hidden = true;
  canvas.hidden = false;
  document.body.classList.add('playing');
  document.title = GAMES[game].name;
  canvas.focus();
  // The game reads its ROM before it first gives the page control back; its folder, which is
  // kept, goes on without it.
  FS.writeFile(path, rom);
  const args = [path, '--native', ...GAMES[game].args], image = '/definitive.bin';
  if (definitive) {
    FS.writeFile(image, new Uint8Array(definitive));
    args.push('--mod', `sonic-sprites-file=${image}`);
    const options = `${folder}/${game}.options`;
    if (localStorage.getItem(fresh(game)) && FS.analyzePath(options).exists) {
      const lines = FS.readFile(options, { encoding: 'utf8' }).split('\n');
      FS.writeFile(options, lines.filter((line) => !line.startsWith('option.sonic-sprites=')).join('\n'));
    }
    localStorage.removeItem(fresh(game));
  }
  const running = module.callMain(args);
  FS.unlink(path);
  if (definitive) FS.unlink(image);
  await running;
}

// ---- The page
let wanted;
$('#file').addEventListener('change', ({ target }) => {
  if (target.files[0]) take(target.files[0], wanted);
  target.value = '';
});
for (const game of Object.keys(GAMES)) {
  $('.play', card(game)).addEventListener('click', () => play(game).catch((error) => {
    console.error(error);
    sessionStorage.setItem('message', `${GAMES[game].name} did not start: ${error.message ?? error}`);
    location.reload();
  }));
  $('.choose', card(game)).addEventListener('click', () => { wanted = game; $('#file').click(); });
  $('.forget', card(game)).addEventListener('click', async () => {
    delete session[game];
    await store('readwrite', (s) => s.delete(game)).catch(() => {});
    show(game);
  });
  show(game);
}
$('.choose', card(DEFINITIVE)).addEventListener('click', () => { wanted = DEFINITIVE; $('#file').click(); });
$('.forget', card(DEFINITIVE)).addEventListener('click', async () => {
  delete session[DEFINITIVE];
  await store('readwrite', (s) => s.delete(DEFINITIVE)).catch(() => {});
  showDefinitive();
});
showDefinitive();
document.addEventListener('dragover', (e) => e.preventDefault());
document.addEventListener('drop', (e) => {
  e.preventDefault();
  if (!$('#home').hidden && e.dataTransfer.files[0]) take(e.dataTransfer.files[0]);
});
say(sessionStorage.getItem('message') ?? '');
sessionStorage.removeItem('message');
