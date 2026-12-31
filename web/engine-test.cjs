// Test of the engine for launchers ($WORK/web/hedge, packaging/engine.sh), as a launcher uses it.
// Usage: node web/engine-test.cjs [screenshot-prefix]. Needs Playwright, and the ROMs in $WORK (build_rom.sh).
const { chromium } = require('playwright');
const http = require('node:http');
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert');

const work = process.env.WORK ?? path.join(__dirname, '..', 'work');
const root = path.join(work, 'web');
const types = { '.js': 'text/javascript', '.wasm': 'application/wasm' };
const shots = process.argv[2];
const ROMS = { '/sonic1.rom': 's1/s1built.bin', '/sonic2.rom': 's2/s2built.bin' };

// The page around has the headers of a launcher whose engines have threads.
const headers = { 'cross-origin-opener-policy': 'same-origin', 'cross-origin-embedder-policy': 'require-corp' };
const HOST = '<!doctype html><title>Launcher</title><style>body { margin: 0 } #app { position: fixed; inset: 0 }</style><div id="app"></div>';
const server = http.createServer((req, res) => {
  if (req.url === '/') return res.writeHead(200, { ...headers, 'content-type': 'text/html' }).end(HOST);
  const file = ROMS[req.url] ? path.join(work, ROMS[req.url]) : path.join(root, path.normalize(new URL(req.url, 'http://x').pathname));
  if (!file.startsWith(work) || !fs.existsSync(file)) return res.writeHead(404).end();
  res.writeHead(200, { ...headers, 'content-type': types[path.extname(file)] ?? 'application/octet-stream' });
  res.end(fs.readFileSync(file));
});

async function mount(page, rom, slug, locale = 'en') {
  return page.evaluate(async ([rom, slug, locale]) => {
    const [{ mount }, specs] = await Promise.all([import('/hedge/app/app.js'), import('/hedge/engine-specs.js')]);
    window.calls = [];
    window.input ??= specs.createInput();
    const host = {
      game: { slug, title: slug }, storage: { namespace: slug }, locale, input: window.input,
      assets: { rom: async () => (rom ? new Uint8Array(await (await fetch(rom)).arrayBuffer()) : new Uint8Array(9)) },
      exit: () => window.calls.push('exit'),
    };
    try { window.handle = await mount(document.getElementById('app'), host); } catch (error) { return error.message; }
    return null;
  }, [rom, slug, locale]);
}
const kept = (page, slug) => page.evaluate(async (slug) => {
  let folder = await navigator.storage.getDirectory();
  try { for (const name of ['hedge', slug]) folder = await folder.getDirectoryHandle(name); } catch { return []; }
  const names = [];
  for await (const name of folder.keys()) names.push(name);
  return names.sort();
}, slug);
// The picture is compared as the player sees it.
const picture = async (page) => (await page.screenshot()).toString('base64');
const moves = async (page, ms = 700) => { const a = await picture(page); await page.waitForTimeout(ms); return a !== await picture(page); };

async function game(browser, slug, url) {
  const page = await (await browser.newContext({ viewport: { width: 1000, height: 560 } })).newPage();
  const errors = [];
  page.on('pageerror', (e) => errors.push(e.message));
  const shot = (name) => shots && page.screenshot({ path: `${shots}${slug}-${name}.png` });
  const press = async (key) => { await page.keyboard.press(key, { delay: 60 }); await page.waitForTimeout(500); };
  await page.goto(url);

  assert.match(await mount(page, null, slug), /not the ROM/, 'a wrong ROM is an error for the launcher');
  assert.strictEqual(await page.locator('iframe').count(), 0, 'and nothing is left');
  assert.deepStrictEqual(await kept(page, slug), []);
  assert.strictEqual(await page.evaluate(() => window.input.suspended), false, 'the launcher has its keys back');

  assert.strictEqual(await mount(page, `/${slug}.rom`, slug), null);
  await page.waitForTimeout(1500);
  assert(await moves(page, 1500), 'it plays');

  // The canvas has the proportion of the frame, or the picture is not as wide as it can be.
  const [width, height] = await page.evaluate(() => {
    const canvas = document.querySelector('iframe').contentDocument.querySelector('canvas');
    return [canvas.width, canvas.height];
  });
  assert(Math.abs(width / height - 1000 / 560) < 0.01, `${width} x ${height}`);

  // Into a level, where savestates are taken (not in its title card, nor with the game's own pause).
  const saved = async () => (await kept(page, slug)).includes(`${slug}.1.nmsv`);
  for (let i = 0; i < 25 && !(await saved()); i++) {
    await press('Enter');
    await page.waitForTimeout(1000);
    await press('F5');
    await page.waitForTimeout(1200);
  }
  assert(await saved(), 'a savestate is kept while playing');
  await shot('play');

  // Esc with the focus in the game, then what the on-screen pad's button does: open, and back.
  await press('Escape');
  await page.waitForTimeout(700);
  await shot('menu');
  await page.evaluate(() => window.input.trigger('menu', { source: 'touch', repeat: false }));
  await page.waitForTimeout(1200);
  assert((await kept(page, slug)).includes(`${slug}.options`), 'the options are kept when the menu closes');

  // Quit, the last of the menu: up from the first.
  await press('Escape');
  await page.waitForTimeout(700);
  await press('ArrowUp');
  await shot('quit');
  await press('Enter');
  await page.waitForFunction(() => window.calls.includes('exit'), null, { timeout: 5000 });
  await page.evaluate(() => window.handle.unmount());
  assert.strictEqual(await page.locator('iframe').count(), 0);
  assert.deepStrictEqual(await kept(page, slug), [`${slug}.1.nmsv`, `${slug}.1.thumb`, `${slug}.options`]);
  assert.strictEqual(await page.evaluate(async () => (await indexedDB.databases()).length), 0, 'and nowhere else');

  // Back in it: the savestate is there.
  await page.reload();
  assert.strictEqual(await mount(page, `/${slug}.rom`, slug), null);
  await page.waitForTimeout(3000);
  await press('F9');
  await page.waitForTimeout(700);
  await shot('back');
  await page.evaluate(() => window.handle.unmount());

  // The SDK alone: pause holds the picture, resume goes on.
  await page.evaluate(async (slug) => {
    const { HedgeSDK } = await import('/hedge/hedge.sdk.js');
    window.heard = [];
    const sdk = new HedgeSDK({ storage: { namespace: 'other' } });
    for (const name of ['start', 'pause', 'resume', 'exit']) sdk.on(name, () => window.heard.push(name));
    window.play = await sdk.assets({ rom: async () => new Uint8Array(await (await fetch(`/${slug}.rom`)).arrayBuffer()) })
      .mount(document.getElementById('app')).start();
  }, slug);
  await page.waitForTimeout(1500);
  await page.evaluate(() => { window.play.pause(); });
  await page.waitForTimeout(300);
  assert(!await moves(page, 1500), 'paused, the picture is still');
  await page.evaluate(() => { window.play.resume(); });
  assert(await moves(page, 1500), 'and then it goes on');
  await page.evaluate(() => window.play.destroy());
  assert.deepStrictEqual(await page.evaluate(() => window.heard), ['start', 'pause', 'resume', 'exit']);
  assert.deepStrictEqual(errors, []);
  console.log(`${slug}: as an engine, right`);
}

/** A phone: the launcher's on-screen pad, in the page around, moves the game's menu. */
async function phone(browser, url) {
  const page = await (await browser.newContext({ viewport: { width: 800, height: 390 }, hasTouch: true, isMobile: true })).newPage();
  await page.goto(url);
  await page.evaluate(async () => {
    const specs = await import('/hedge/engine-specs.js');
    window.input = specs.createInput();
    window.pad = specs.createTouchPad(document.body, { layout: specs.TOUCH_LAYOUTS.megadrive });
    specs.exposeAsGamepad(window.pad);
    specs.connectTouchPad(window.pad, window.input);
  });
  assert.strictEqual(await mount(page, '/sonic1.rom', 'sonic1'), null);
  await page.waitForTimeout(1500);
  const touch = async (selector) => {
    const box = await page.locator(selector).first().boundingBox();
    const cdp = await page.context().newCDPSession(page);
    const point = { x: box.x + box.width / 2, y: box.y + box.height / 2 };
    await cdp.send('Input.dispatchTouchEvent', { type: 'touchStart', touchPoints: [point] });
    await page.waitForTimeout(90);
    await cdp.send('Input.dispatchTouchEvent', { type: 'touchEnd', touchPoints: [] });
    await page.waitForTimeout(700);
  };
  const start = page.locator('.wg-tp-key', { hasText: 'Start' });
  assert(await start.isVisible(), 'the pad is there while the game plays');
  // Focus lost to the page around, as a touch on it does.
  await page.evaluate(() => { document.body.tabIndex = -1; document.body.focus(); });
  await page.waitForTimeout(200);
  for (let i = 0; i < 8; i++) { await touch('.wg-tp-key:has-text("Start")'); await page.waitForTimeout(900); }
  await page.waitForTimeout(3000);
  if (shots) await page.screenshot({ path: `${shots}phone-play.png` });
  await touch('.wg-tp-key.is-pause');
  await page.waitForTimeout(700);
  if (shots) await page.screenshot({ path: `${shots}phone-menu.png` });
  const states = await page.evaluate(() => document.querySelector('iframe').contentWindow.navigator.getGamepads().filter(Boolean).length);
  assert.strictEqual(states, 1, 'the game sees the pad');
  // The pad's C is the game's C, its button 2.
  const c = await page.evaluate(() => {
    const view = document.querySelector('iframe').contentWindow, pad = window.pad.gamepad, own = pad.buttons[5];
    pad.buttons[5] = { pressed: true, touched: true, value: 1 };
    const seen = view.navigator.getGamepads().find(Boolean).buttons.map((b) => b.pressed);
    pad.buttons[5] = own;
    return [seen[2], seen[5]];
  });
  assert.deepStrictEqual(c, [true, false]);
  await page.evaluate(() => window.handle.unmount());
  console.log('phone: the on-screen pad, right');
}

/** The browser leaves the focus in the page around: the keys reach the game all the same. */
async function unfocused(browser, url) {
  const context = await browser.newContext({ viewport: { width: 1000, height: 560 } });
  await context.addInitScript(() => { window.focus = () => {}; HTMLElement.prototype.focus = () => {}; });
  const page = await context.newPage();
  await page.goto(url);
  assert.strictEqual(await mount(page, '/sonic1.rom', 'sonic1'), null);
  await page.waitForTimeout(2500);
  assert.strictEqual(await page.evaluate(() => document.activeElement === document.body), true);
  // Esc is the launcher's, once; the arrows and Enter are the game's: up from the first item, Quit.
  for (const key of ['Escape', 'ArrowUp', 'Enter']) { await page.keyboard.press(key, { delay: 60 }); await page.waitForTimeout(900); }
  await page.waitForFunction(() => window.calls.includes('exit'), null, { timeout: 5000 });
  await page.evaluate(() => window.handle.unmount());
  console.log('without the focus: the keys, right');
}

(async () => {
  await new Promise((resolve) => server.listen(0, resolve));
  const url = `http://localhost:${server.address().port}/`;
  const browser = await chromium.launch();
  try {
    const all = await Promise.allSettled([game(browser, 'sonic1', url), game(browser, 'sonic2', url), phone(browser, url), unfocused(browser, url)]);
    for (const { reason } of all) if (reason) console.error(reason);
    if (all.some(({ reason }) => reason)) process.exitCode = 1;
    else console.log('engine: all checks pass');
  } finally {
    await browser.close();
    server.close();
  }
})();
