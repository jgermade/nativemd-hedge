// The app of the engine, as a launcher mounts it (`EngineApp` of @wasm-gaming/engine-specs). The
// games have their own menu, so there is little to do: to give them what they need, and to leave.

import { HedgeSDK } from '../hedge.sdk.js';

const TEXT = {
  en: { stopped: 'The game stopped', back: 'Back' },
  es: { stopped: 'El juego se ha detenido', back: 'Volver' },
};

/** The game ended by itself: its last words, and the way out. */
function showCrash(target, error, text, leave) {
  const box = document.createElement('div');
  box.setAttribute('role', 'alert');
  box.style.cssText = 'position: absolute; inset: 0; display: grid; place-content: center; justify-items: center; gap: 16px; '
    + 'padding: 24px; background: #000c; color: #fff; font: 16px system-ui, sans-serif; text-align: center;';
  const title = document.createElement('strong');
  title.textContent = text.stopped;
  const why = document.createElement('span');
  why.textContent = error.message;
  const button = document.createElement('button');
  button.textContent = text.back;
  button.style.cssText = 'font: inherit; padding: 10px 24px;';
  button.addEventListener('click', leave);
  box.append(title, why, button);
  target.append(box);
  button.focus();
  return box;
}

export async function mount(target, host) {
  const text = TEXT[host.locale] ?? TEXT.en;
  let crash = null, play = null;
  const sdk = new HedgeSDK()
    .assets({ rom: host.assets.rom, definitive: host.assets.definitive })
    .storage({ namespace: host.storage.namespace })
    .mount(target)
    .on('leave', () => host.exit())
    .on('crash', ({ detail }) => {
      host.input.resume();
      crash = showCrash(target, detail, text, () => host.exit());
    });
  // The pause button of the on-screen pad, and Esc with the focus out of the game. With a real
  // controller the game has seen Select already.
  const off = host.input.on((action, detail) => {
    if (crash) { if (action === 'accept' || action === 'back') host.exit(); }
    else if (action === 'menu' && detail?.source !== 'gamepad') play?.menu();
  });
  host.input.suspend();
  try {
    play = await sdk.start();
  } catch (error) {
    off();
    host.input.resume();
    throw error;
  }
  return {
    async unmount() {
      off();
      crash?.remove();
      await play.destroy();
      host.input.resume();
    },
  };
}
