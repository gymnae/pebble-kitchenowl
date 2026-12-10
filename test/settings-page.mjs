// Loads src/config/settings.html in Chromium with a fake Pebble bridge that runs the real
// phone code (core.js) against a KitchenOwl server, logs in, picks a list, renders the icons
// and takes screenshots. Run inside the Playwright image (see test/README.md):
//   KO_URL=http://localhost:8080 OUT=/out node test/settings-page.mjs
import { chromium } from 'playwright';
import { createRequire } from 'module';
import fs from 'fs';
import path from 'path';

const require = createRequire(import.meta.url);
const { Core } = require('../src/pkjs/core.js');

const KO_URL = process.env.KO_URL;
const OUT = process.env.OUT || '.';
const page_html = path.resolve(path.dirname(new URL(import.meta.url).pathname), '../src/config/settings.html');

const data = {};
const core = new Core({
  storage: {
    getItem: (k) => (k in data ? data[k] : null),
    setItem: (k, v) => { data[k] = String(v); },
    removeItem: (k) => { delete data[k]; },
  },
  transport: (method, url, headers, body, binary) =>
    fetch(url, { method, headers, body }).then(async (r) => ({ status: r.status, body: binary ? await r.arrayBuffer() : await r.text() })),
  send: (dict, ack) => setTimeout(ack, 0),
  log: () => {},
});

const browser = await chromium.launch();
const page = await browser.newPage({ viewport: { width: 400, height: 860 }, deviceScaleFactor: 2 });
page.on('console', (m) => console.log('[page]', m.text()));
page.on('dialog', (d) => d.accept());
await page.exposeFunction('__toPkjs', async (msg) => JSON.stringify(await core.onPageMessage(msg)));
await page.addInitScript(() => {
  const listeners = {};
  window.Pebble = {
    addEventListener(type, cb) { (listeners[type] ||= []).push(cb); },
    sendMessage: (target, msg) => window.__toPkjs(msg).then(JSON.parse),
  };
  window.addEventListener('load', () => (listeners.ready || []).forEach((cb) => cb({ target: 'pkjs' })));
});

await page.goto('file://' + page_html);
await page.waitForSelector('#connect:not(.hidden)');
await page.screenshot({ path: `${OUT}/settings-connect.png`, fullPage: true });

await page.fill('#server', KO_URL);
await page.fill('#username', 'pebble');
await page.fill('#password', 'secret-pw-123');
await page.click('#connect-btn');
await page.waitForSelector('#connected:not(.hidden)');
await page.waitForFunction(() => /icons loaded|unavailable/.test(document.getElementById('icon-text').textContent), null, { timeout: 120000 });
console.log('icon status:', await page.textContent('#icon-text'));
await page.screenshot({ path: `${OUT}/settings-connected.png`, fullPage: true });

// Dump rendered icons as a contact sheet for checking by eye
const icons28 = JSON.parse(data.ko_icons_28 || '{}');
const map = JSON.parse(data.ko_icon_map || '{}');
const names = Object.fromEntries(Object.entries(map).map(([k, v]) => [v, k]));
fs.writeFileSync(`${OUT}/icons28.json`, JSON.stringify({ icons: icons28, names }));
// The whole phone-side store, e.g. to seed the emulator (test/seed-emulator.py)
fs.writeFileSync(`${OUT}/storage.json`, JSON.stringify(data));
console.log('rendered 28px icons:', Object.keys(icons28).length);
await browser.close();
