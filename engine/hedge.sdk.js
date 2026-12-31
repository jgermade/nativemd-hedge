// Both games as an engine for other programs, with the contract of @wasm-gaming/engine-specs:
//
//   const play = await new HedgeSDK()
//     .assets({ rom: () => readRom() })          // Sonic 1 or 2: the ROM says which
//     .storage({ namespace: 'sonic1' })          // -> OPFS hedge/sonic1/
//     .mount(document.querySelector('#stage'))
//     .start();
//   play.menu(); play.pause(); play.resume(); await play.destroy();
//
// The game goes in a frame of its own: its keys (Esc is its menu) and its canvas do not mix with the
// program around, and nothing of it is left when the frame goes.

import { EnginePlayBase, EngineSDKBase } from './engine-specs.js';

const ID = 'hedge';

/** The ROMs the C was made from: revision 01, unmodified. As in web/player.js. */
const GAMES = {
  '1b7f6635bd713f37f3c2f44f302b872c2e3c5f56e63637918dad4637146900fd': { name: 'sonic1', args: [] },
  '193bc4064ce0daf27ea9e908ed246d87ec576cc294833badebb590b6ad8e8f6b': { name: 'sonic2', args: ['--windowed'] },
};
/** Not a game: the image that the mod of Sonic's sprites reads, in either of them. */
const DEFINITIVE = 'b79b1e1f5afe10116def2e0f931f9555c04dc578c8cdc3acc703275ce401cc41';

const SPEC = {
  config: {},
  options: {},
  assets: {
    rom: { allowedTypes: ['.bin', '.md', '.gen'], description: 'The ROM of Sonic 1 or Sonic 2, revision 01', live: false },
    definitive: { allowedTypes: ['.bin', '.md', '.gen'], description: 'Optional: the image of Sonic 1 Definitive, for the mod of Sonic\'s sprites', live: false },
  },
  storage: { namespace: { default: 'default', description: 'Folder of the options and savestates, inside of hedge/', live: false } },
};

const FOLDER = '/game';                          // in the module's own files
const KEPT = /^sonic[12]\.(options|[0-9]+\.(nmsv|thumb))$/;
/** Its presence says that the mod has already been put on for the image given. */
const SPRITES_SEEN = 'sonic-sprites.seen';

async function bytesOf(asset) {
  const value = typeof asset === 'function' ? await asset() : asset;
  if (value === undefined || value === null) return null;
  if (value instanceof Uint8Array) return value;
  if (value instanceof ArrayBuffer) return new Uint8Array(value);
  throw new TypeError('hedge: an asset is its bytes, or a function that returns them');
}

async function sha256(bytes) {
  const digest = new Uint8Array(await crypto.subtle.digest('SHA-256', bytes));
  return Array.from(digest, (b) => b.toString(16).padStart(2, '0')).join('');
}

// ---- The folder kept, in OPFS
async function openFolder(namespace) {
  let folder = await navigator.storage.getDirectory();
  for (const name of [ID, namespace]) folder = await folder.getDirectoryHandle(name, { create: true });
  return folder;
}
async function readKept(folder) {
  const files = new Map();
  for await (const [name, handle] of folder.entries()) {
    if (handle.kind !== 'file' || !(KEPT.test(name) || name === SPRITES_SEEN)) continue;
    files.set(name, new Uint8Array(await (await handle.getFile()).arrayBuffer()));
  }
  return files;
}
async function writeKept(folder, name, bytes) {
  const file = await (await folder.getFileHandle(name, { create: true })).createWritable();
  await file.write(bytes);
  await file.close();                            // the file is only replaced now, whole
}

/** What keeps a game's files: those that changed since the last time go to the folder, in order. */
function keeper(folder, FS) {
  const stamp = (name) => {
    const { mtime, size } = FS.stat(`${FOLDER}/${name}`);
    return `${Number(mtime)} ${size}`;
  };
  const names = () => FS.readdir(FOLDER).filter((name) => KEPT.test(name));
  const saved = new Map(names().map((name) => [name, stamp(name)]));
  let writing = Promise.resolve();
  return () => {
    for (const name of names()) {
      const now = stamp(name);
      if (saved.get(name) === now) continue;
      saved.set(name, now);
      const bytes = FS.readFile(`${FOLDER}/${name}`);
      writing = writing.then(() => writeKept(folder, name, bytes)).catch((error) => {
        saved.delete(name);                      // tried again the next time
        console.warn(`hedge: ${name} is not kept`, error);
      });
    }
    return writing;
  };
}

// ---- The frame
const PAGE = `<!doctype html><meta charset="utf-8"><title>nativemd-hedge</title>
<style>html, body { margin: 0; height: 100%; overflow: hidden; background: #000 }
canvas { display: block; width: 100vw; height: 100vh; outline: none; touch-action: none }</style>
<canvas id="canvas" tabindex="-1"></canvas>`;

async function openFrame(target) {
  const frame = document.createElement('iframe');
  frame.title = 'nativemd-hedge';
  frame.allow = 'autoplay; fullscreen; gamepad';
  frame.style.cssText = 'position: absolute; inset: 0; width: 100%; height: 100%; border: 0;';
  frame.srcdoc = PAGE;                           // no address to go to: it works without network
  const loaded = new Promise((resolve) => { frame.addEventListener('load', resolve, { once: true }); });
  target.append(frame);
  await loaded;
  return frame;
}

function loadScript(frame, src) {
  return new Promise((resolve, reject) => {
    const script = frame.contentDocument.createElement('script');
    script.src = src;
    script.onload = resolve;
    script.onerror = () => reject(new Error(`hedge: ${src} did not load`));
    frame.contentDocument.head.append(script);
  });
}

/**
 * The controllers of the program around, on-screen ones too, which only that page knows. An on-screen
 * Mega Drive pad gives C as button 5, where the game has Z (nothing in these games): C is its button 2.
 */
function sharePads(view, signal) {
  const own = view.navigator.getGamepads?.bind(view.navigator) ?? (() => []);
  const drawn = (pad) => pad && !(pad instanceof Gamepad) && !(pad instanceof view.Gamepad);
  const asGame = (pad) => {
    if (!drawn(pad) || !pad.buttons[5]?.pressed) return pad;
    const buttons = [...pad.buttons];
    [buttons[2], buttons[5]] = [buttons[5], buttons[2]];
    return { id: pad.id, index: pad.index, connected: pad.connected, mapping: pad.mapping, timestamp: pad.timestamp, axes: pad.axes, buttons };
  };
  view.navigator.getGamepads = () => {
    const around = Array.from(navigator.getGamepads?.() ?? []);
    return around.some(Boolean) ? around.map(asGame) : own();
  };
  for (const type of ['gamepadconnected', 'gamepaddisconnected']) {
    window.addEventListener(type, ({ gamepad }) => {
      const event = new view.Event(type);
      Object.defineProperty(event, 'gamepad', { value: gamepad });
      view.dispatchEvent(event);
    }, { signal });
  }
}

export class HedgePlay extends EnginePlayBase {
  #target = null;
  /** The session: { frame, view, save, stop, held, ended }. */
  #session = null;

  constructor(init, events) { super(SPEC, init, events); }

  async mounted(target) {
    // A frame that is moved begins again, so the game does too, with what it had kept.
    const wasOpen = this.#session !== null;
    if (wasOpen) await this.close();
    this.#target = target;
    if (wasOpen) await this.open();
  }

  async open() {
    if (!this.#target) throw new Error('hedge: mount() it before start()');
    await this.close();
    const [assets, { namespace }] = [await this.assets(), await this.storage()];
    if (!/^[\w+-][\w.+-]*$/.test(namespace.value)) throw new Error(`hedge: "${namespace.value}" is not a name for a folder`);
    const [rom, definitive] = await Promise.all([bytesOf(assets.rom.value), bytesOf(assets.definitive.value)]);
    // What is wrong with a ROM is known before anything is shown.
    if (!rom) throw new TypeError('hedge: the ROM is missing: assets({ rom }) takes its bytes, or a function that returns them');
    const game = GAMES[await sha256(rom)];
    if (!game) throw new Error('hedge: this is not the ROM of Sonic 1 or Sonic 2 it needs: revision 01, unmodified');
    if (definitive && (await sha256(definitive)) !== DEFINITIVE) {
      throw new Error('hedge: this is not the image of Sonic 1 Definitive it needs: the 2021 Sonic Hacking Contest\'s, unmodified');
    }
    const folder = await openFolder(namespace.value);
    const files = await readKept(folder);

    const stop = new AbortController();
    const frame = await openFrame(this.#target);
    const session = { frame, view: frame.contentWindow, stop, held: null, save: async () => {}, ended: false };
    this.#session = session;
    try {
      await this.#boot(session, { game, rom, definitive, folder, files });
    } catch (error) {
      await this.close();
      throw error;
    }
  }

  async #boot(session, { game, rom, definitive, folder, files }) {
    const { frame, view, stop: { signal } } = session;
    const canvas = frame.contentDocument.querySelector('canvas');
    sharePads(view, signal);

    // The game waits for an animation frame between two of its own: without them, it is stopped.
    const nextFrame = view.requestAnimationFrame.bind(view);
    let width = canvas.width;
    view.requestAnimationFrame = (callback) => {
      // When it starts, the engine widens its window as on a desktop, and the canvas gets another
      // proportion than the frame's: a resize makes SDL measure it again.
      if (canvas.width !== width) {
        width = canvas.width;
        const right = canvas.height * canvas.clientWidth / canvas.clientHeight;
        if (Math.abs(width - right) > 4) setTimeout(() => view.dispatchEvent(new view.Event('resize')));
      }
      if (!session.held) return nextFrame(callback);
      session.held.push(callback);
      return 0;
    };
    // A touch on the program around (its on-screen pad) takes the focus from the frame, and SDL
    // gives no controller to a window without it.
    view.addEventListener('blur', (event) => {
      if (!document.hasFocus()) return;
      event.stopImmediatePropagation();
      setTimeout(() => { if (!session.ended) this.focus(); });
    }, { capture: true });
    // A browser may also leave the focus in the page around: its keys go to the game too. Not the ones
    // that page takes for itself (a launcher's Esc) nor what is written in a field of it.
    for (const type of ['keydown', 'keyup']) {
      window.addEventListener(type, (event) => {
        if (event.defaultPrevented || session.ended || event.target.closest?.('input, textarea, select, [contenteditable]')) return;
        const { key, code, keyCode, repeat, ctrlKey, shiftKey, altKey, metaKey } = event;
        const passed = canvas.dispatchEvent(new view.KeyboardEvent(type, {
          key, code, keyCode, which: keyCode, repeat, ctrlKey, shiftKey, altKey, metaKey, bubbles: true, cancelable: true,
        }));
        if (!passed) event.preventDefault();
        if (type === 'keyup') this.focus();      // between two keys: none is left held
      }, { signal });
    }
    view.addEventListener('pointerdown', () => this.focus());

    const log = [];
    let started = false, fail;
    const failed = new Promise((_, reject) => { fail = reject; });
    failed.catch(() => {});
    const finish = (code, why) => {
      if (session.ended) return;
      session.ended = true;
      // The game's own last words say more than an abort's.
      const error = code ? new Error(`hedge: the game stopped: ${log.at(-1) ?? why}`) : null;
      if (!started) return fail(error ?? new Error('hedge: the game ended before it started'));
      session.save().then(() => (error ? this.emit('crash', error) : this.emit('leave')));
    };

    await loadScript(frame, new URL(`${game.name}.js`, import.meta.url).href);
    const module = await Promise.race([failed, view.createGame({
      canvas,
      print: (line) => console.log(line),
      printErr: (line) => { console.warn(line); log.push(line); if (log.length > 20) log.shift(); },
      onAbort: (why) => finish(1, why),
      onExit: (code) => finish(code, `error ${code}`),
    })]);

    // The browser lets sound start only after a gesture, which may be on the page around.
    const sound = () => {
      const context = module.SDL2?.audioContext;
      if (context?.state === 'suspended') context.resume().catch(() => {});
    };
    for (const type of ['pointerdown', 'pointerup', 'touchend', 'keydown']) {
      for (const from of [window, view]) from.addEventListener(type, sound, { capture: true, passive: true, signal });
    }

    const { FS } = module, path = `${FOLDER}/${game.name}.bin`, args = [path, '--native', ...game.args];
    FS.mkdir(FOLDER);
    if (definitive && !files.has(SPRITES_SEEN)) {
      // The options saved without the image say "original": the mod is on the first time there is one.
      const name = `${game.name}.options`, options = files.get(name);
      if (options) {
        const lines = new TextDecoder().decode(options).split('\n').filter((line) => !line.startsWith('option.sonic-sprites='));
        files.set(name, new TextEncoder().encode(lines.join('\n')));
      }
      await writeKept(folder, SPRITES_SEEN, new Uint8Array());
    } else if (!definitive && files.has(SPRITES_SEEN)) {
      await folder.removeEntry(SPRITES_SEEN);
    }
    for (const [name, bytes] of files) if (KEPT.test(name)) FS.writeFile(`${FOLDER}/${name}`, bytes);
    const save = keeper(folder, FS);
    session.save = async () => save();
    const every = setInterval(save, 1000);       // the game writes when its menu closes, and savestates
    signal.addEventListener('abort', () => clearInterval(every));
    window.addEventListener('pagehide', save, { signal });
    document.addEventListener('visibilitychange', save, { signal });

    // The game reads its ROM before it first gives control back; then neither is needed.
    FS.writeFile(path, rom);
    if (definitive) {
      FS.writeFile('/definitive.bin', definitive);
      args.push('--mod', 'sonic-sprites-file=/definitive.bin');
    }
    Promise.resolve(module.callMain(args)).catch((error) => { if (error?.name !== 'ExitStatus') finish(1, error); });
    FS.unlink(path);
    if (definitive) FS.unlink('/definitive.bin');
    if (session.ended) await failed;
    started = true;
    this.focus();
  }

  /** The keys go to the game. */
  focus() {
    const { view, frame } = this.#session ?? {};
    view?.focus();
    frame?.contentDocument?.querySelector('canvas')?.focus({ preventScroll: true });
  }

  /** What Esc does: opens the game's menu, or goes back in it. */
  menu() {
    const { view, frame, ended, held } = this.#session ?? {};
    if (!view || ended || held) return;
    for (const type of ['keydown', 'keyup']) {
      frame.contentDocument.querySelector('canvas').dispatchEvent(new view.KeyboardEvent(type, {
        key: 'Escape', code: 'Escape', keyCode: 27, which: 27, bubbles: true, cancelable: true,
      }));
    }
  }

  /** Stops the game as it is, without its menu. */
  pause() {
    const session = this.#session;
    if (!session || session.held) return;
    session.held = [];
    this.emit('pause', { owner: 'host' });
  }

  resume() {
    const session = this.#session;
    if (!session?.held) return;
    const waiting = session.held;
    session.held = null;
    for (const callback of waiting) session.view.requestAnimationFrame(callback);
    this.focus();
    this.emit('resume', { owner: 'host' });
  }

  async close() {
    const session = this.#session;
    this.#session = null;
    if (!session) return;
    session.ended = true;
    session.stop.abort();
    try { await session.save(); } finally { session.frame.remove(); }
  }
}

/** It also emits `leave`, when the player quits in the game's menu, and `crash`, with the error. */
export class HedgeSDK extends EngineSDKBase {
  static id = ID;
  static version = '0.0.0-dev';
  static displayName = 'nativemd-hedge';

  createPlay(init, events) { return new HedgePlay(init, events); }
}

export default HedgeSDK;
