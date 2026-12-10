// End-to-end test of core.js against a real KitchenOwl server.
//   KO_URL=http://localhost:8080 node --test test/integration.test.js
// Needs a fresh server (the test runs KitchenOwl's onboarding to create the first user).
var test = require('node:test');
var assert = require('node:assert');
var Core = require('../src/pkjs/core').Core;
var protocol = require('../src/pkjs/protocol');

var KO_URL = process.env.KO_URL;

function fetchTransport(method, url, headers, body, binary) {
  return fetch(url, { method: method, headers: headers, body: body }).then(function (res) {
    return (binary ? res.arrayBuffer() : res.text()).then(function (b) { return { status: res.status, body: b }; });
  });
}

function memoryStorage() {
  var data = {};
  return {
    getItem: function (k) { return data.hasOwnProperty(k) ? data[k] : null; },
    setItem: function (k, v) { data[k] = String(v); },
    removeItem: function (k) { delete data[k]; }
  };
}

function makeCore() {
  var sent = [];
  var core = new Core({
    storage: memoryStorage(),
    transport: fetchTransport,
    log: function () {},
    send: function (dict, ack) { sent.push(dict); setTimeout(ack, 0); }
  });
  return { core: core, sent: sent };
}

function wait(ms) { return new Promise(function (r) { setTimeout(r, ms); }); }

function itemsFrom(sent) {
  // Last complete item transfer
  var chunks = sent.filter(function (m) { return m.Kind === protocol.Kind.ITEMS; });
  var lastStart = -1;
  chunks.forEach(function (m, i) { if (m.Index === 0) lastStart = i; });
  var text = chunks.slice(lastStart).map(function (m) { return m.Text; }).join('');
  return text.split('\x1e').filter(Boolean).map(function (r) {
    var f = r.split('\x1f');
    return { id: +f[0], icon: +f[1], name: f[2], desc: f[3] };
  });
}

function api(method, path, token, body) {
  var headers = { 'Content-Type': 'application/json' };
  if (token) headers.Authorization = 'Bearer ' + token;
  return fetch(KO_URL + '/api' + path, { method: method, headers: headers, body: body ? JSON.stringify(body) : undefined })
    .then(function (r) { return r.json(); });
}

test('full flow against KitchenOwl', { skip: !KO_URL && 'set KO_URL' }, async function () {
  // First user and a household with a list
  var onboard = await api('POST', '/onboarding', null, { username: 'pebble', name: 'Pebble', password: 'secret-pw-123' });
  var admin = onboard.access_token;
  assert.ok(admin, 'onboarding: ' + JSON.stringify(onboard));
  var household = await api('POST', '/household', admin, { name: 'Home', member: [] });
  assert.ok(household.id, JSON.stringify(household));

  var t = makeCore();
  var core = t.core;

  // Not configured yet
  await core.onAppMessage({ Cmd: protocol.Cmd.REFRESH, IconSize: 24 });
  assert.strictEqual(t.sent.pop().Status, protocol.Status.NOT_CONFIGURED);

  // Wrong password
  var bad = await core.onPageMessage({ type: 'login', server: KO_URL, username: 'pebble', password: 'nope' });
  assert.ok(!bad.connected);
  assert.ok(bad.error);

  // Login: only a long-lived token is stored
  var state = await core.onPageMessage({ type: 'login', server: KO_URL, username: 'pebble', password: 'secret-pw-123' });
  assert.ok(state.connected, JSON.stringify(state));
  var cfg = JSON.parse(core.env.storage.getItem('ko_config'));
  assert.ok(cfg.token);
  assert.ok(!JSON.stringify(cfg).includes('secret-pw-123'));
  assert.strictEqual(state.households.length, 1);
  assert.ok(state.households[0].lists.length >= 1, 'household has a default list');
  // One household with lists: the first list is picked automatically
  assert.strictEqual(state.listId, state.households[0].lists[0].id);
  await wait(300);

  // Add by voice: split and amounts
  t.sent.length = 0;
  await core.onAppMessage({ Cmd: protocol.Cmd.ADD, ItemName: '2 litres of milk and eggs', ItemDesc: '', Voice: 1 });
  await wait(1500);
  var items = itemsFrom(t.sent);
  var names = items.map(function (i) { return i.name; }).sort();
  assert.ok(names.indexOf('Milk') >= 0 && names.indexOf('Eggs') >= 0, JSON.stringify(items));
  var milk = items.filter(function (i) { return i.name === 'Milk'; })[0];
  assert.strictEqual(milk.desc, '2 litres');
  assert.ok(t.sent.some(function (m) { return m.Status === protocol.Status.INFO && /Added/.test(m.Text || ''); }));

  // Amount chip
  t.sent.length = 0;
  await core.onAppMessage({ Cmd: protocol.Cmd.SET_DESC, ItemId: milk.id, ItemDesc: '3 litres' });
  await wait(1500);
  milk = itemsFrom(t.sent).filter(function (i) { return i.name === 'Milk'; })[0];
  assert.strictEqual(milk.desc, '3 litres');

  // Tick off
  t.sent.length = 0;
  await core.onAppMessage({ Cmd: protocol.Cmd.TICK, ItemId: milk.id });
  await wait(1500);
  items = itemsFrom(t.sent);
  assert.ok(!items.some(function (i) { return i.name === 'Milk'; }), JSON.stringify(items));

  // Recent items now include milk
  t.sent.length = 0;
  await core.onAppMessage({ Cmd: protocol.Cmd.GET_PICKS, Kind: protocol.Kind.RECENT });
  await wait(200);
  var recent = t.sent.filter(function (m) { return m.Kind === protocol.Kind.RECENT; });
  assert.ok(recent.length && /Milk/.test(recent[0].Text), JSON.stringify(recent));

  // Suggestions answer (possibly empty on a fresh server)
  t.sent.length = 0;
  await core.onAppMessage({ Cmd: protocol.Cmd.GET_PICKS, Kind: protocol.Kind.SUGGESTED });
  await wait(200);
  assert.ok(t.sent.some(function (m) { return m.Kind === protocol.Kind.SUGGESTED; }));

  // Lists picker and switching
  t.sent.length = 0;
  await core.onAppMessage({ Cmd: protocol.Cmd.GET_PICKS, Kind: protocol.Kind.LISTS });
  await wait(200);
  var lists = t.sent.filter(function (m) { return m.Kind === protocol.Kind.LISTS; });
  assert.ok(lists.length && /Home/.test(lists[0].Text), JSON.stringify(lists));
  var listId = +lists[0].Text.split('\x1f')[0];
  t.sent.length = 0;
  await core.onAppMessage({ Cmd: protocol.Cmd.SELECT_LIST, ItemId: listId });
  assert.ok(t.sent.some(function (m) { return m.Status === protocol.Status.OK; }));

  // Icons: font from the server, map from GitHub for the server's version
  var src = await core.onPageMessage({ type: 'iconSource' });
  if (src.error) {
    console.log('icons unavailable: ' + src.error);
  } else {
    assert.ok(src.codepoints.length > 100);
    assert.ok(src.font.length > 1000);
    var bitmap = Buffer.alloc(3 * 24, 0xff).toString('base64');
    var sizes = { 24: {} };
    src.codepoints.forEach(function (cp) { sizes[24][cp] = bitmap; });
    await core.onPageMessage({ type: 'iconBitmaps', sizes: sizes });
    // A fresh server has no default items: give "Apple" its icon like KitchenOwl's defaults do
    var created = await api('POST', '/household/' + household.id + '/item', admin, { name: 'Apple', icon: 'apple' });
    assert.ok(created.id, JSON.stringify(created));
    t.sent.length = 0;
    await core.onAppMessage({ Cmd: protocol.Cmd.ADD, ItemName: 'apple', ItemDesc: '', Voice: 1 });
    await wait(1500);
    var apple = itemsFrom(t.sent).filter(function (i) { return i.name === 'Apple'; })[0];
    assert.ok(apple && apple.icon > 0, 'apple has an icon: ' + JSON.stringify(apple));
    assert.ok(t.sent.some(function (m) { return m.IconData && m.IconData[0] === 24; }), 'icon bitmaps sent');
  }

  // Disconnect revokes the token
  var token = JSON.parse(core.env.storage.getItem('ko_config')).token;
  state = await core.onPageMessage({ type: 'logout' });
  assert.ok(!state.connected);
  var res = await fetch(KO_URL + '/api/household', { headers: { Authorization: 'Bearer ' + token } });
  assert.strictEqual(res.status, 401);
});
