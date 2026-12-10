// Unit tests for the phone-side helpers: node --test test/
var test = require('node:test');
var assert = require('node:assert');
var path = require('path');
var fs = require('fs');

var protocol = require('../src/pkjs/protocol');
var voice = require('../src/pkjs/voice');
var icons = require('../src/pkjs/icons');
var kitchenowl = require('../src/pkjs/kitchenowl');

test('normalizeServer', function () {
  assert.strictEqual(kitchenowl.normalizeServer('kitchen.example.com/'), 'https://kitchen.example.com');
  assert.strictEqual(kitchenowl.normalizeServer(' http://10.0.0.2:8080/api/ '), 'http://10.0.0.2:8080');
  assert.strictEqual(kitchenowl.normalizeServer(''), '');
});

test('truncateUtf8 keeps whole characters', function () {
  assert.strictEqual(protocol.truncateUtf8('Milk', 39), 'Milk');
  var t = protocol.truncateUtf8('Äpfel Äpfel Äpfel Äpfel Äpfel Äpfel Äpfel', 20);
  assert.ok(protocol.utf8Length(t) <= 20, t);
  assert.ok(t.endsWith('…'));
  var e = protocol.truncateUtf8('🥛🥛🥛🥛🥛🥛', 10);
  assert.ok(protocol.utf8Length(e) <= 10);
  assert.ok(!/[\uD800-\uDBFF]$/.test(e.replace('…', '')));
});

test('encodeChunks splits at the byte limit and counts entries', function () {
  var entries = [];
  for (var i = 0; i < 100; i++) entries.push({ id: i, icon: 300 + i, name: 'Item number ' + i + ' with a long name', desc: '500g' });
  var msgs = protocol.encodeChunks(protocol.Kind.ITEMS, entries, protocol.MAX_ITEMS);
  assert.ok(msgs.length > 1);
  var total = 0;
  msgs.forEach(function (m, n) {
    assert.strictEqual(m.Count, 80);
    assert.strictEqual(m.Index, total);
    assert.ok(protocol.utf8Length(m.Text) <= 900);
    total += m.Text.split('\x1e').filter(Boolean).length;
  });
  assert.strictEqual(total, 80);
  var empty = protocol.encodeChunks(protocol.Kind.SUGGESTED, [], protocol.MAX_PICKS);
  assert.deepStrictEqual(empty, [{ Kind: 1, Count: 0, Index: 0, Text: '' }]);
});

test('encodeChunks removes separators from names', function () {
  var m = protocol.encodeChunks(0, [{ id: 1, icon: 0, name: 'a\x1eb\x1fc', desc: '' }], 10)[0];
  assert.strictEqual(m.Text, '1\x1f0\x1fa b c\x1f\x1e');
});

test('encodeIcons packs size, code point and rows', function () {
  var rows = new Array(3 * 24).fill(0xff);
  var msgs = protocol.encodeIcons(24, [{ cp: 0x1234, rows: rows }, { cp: 0x100, rows: rows }]);
  assert.strictEqual(msgs.length, 1);
  var d = msgs[0].IconData;
  assert.strictEqual(d[0], 24);
  assert.deepStrictEqual(d.slice(1, 3), [0x34, 0x12]);
  assert.strictEqual(d.length, 1 + 2 * (2 + 72));
});

test('voice: amounts and lists', function () {
  assert.deepStrictEqual(voice.parse('Milk.', true), [{ name: 'Milk', desc: '' }]);
  assert.deepStrictEqual(voice.parse('2 litres of milk, eggs and bread', true), [
    { name: 'Milk', desc: '2 litres' }, { name: 'Eggs', desc: '' }, { name: 'Bread', desc: '' }
  ]);
  assert.deepStrictEqual(voice.parse('500g Mehl und zwei Zitronen', true), [
    { name: 'Mehl', desc: '500g' }, { name: 'Zitronen', desc: '2' }
  ]);
  assert.deepStrictEqual(voice.parse('milk 2l', true), [{ name: 'Milk', desc: '2l' }]);
  assert.deepStrictEqual(voice.parse('salt and pepper', false), [{ name: 'Salt and pepper', desc: '' }]);
  assert.deepStrictEqual(voice.parse('an apple', true), [{ name: 'Apple', desc: '' }]);
});

test('base64 round trip', function () {
  var bytes = [0, 1, 2, 250, 251, 252, 253, 254, 255, 7];
  for (var n = 0; n <= bytes.length; n++) {
    var part = bytes.slice(0, n);
    var b64 = icons.toBase64(part);
    assert.strictEqual(b64, Buffer.from(part).toString('base64'));
    assert.deepStrictEqual(icons.fromBase64(b64), part);
  }
});

test('parseIconMap reads item_icons.dart', function () {
  var src = [
    'static const Map<String, IconData> map = {',
    '  "almond": almond,',
    '  "apple_jam": apple_jam,',
    '};',
    'static const IconData almond = IconData(0x100, fontFamily: _kFontFam);',
    'static const IconData apple_jam = IconData(0x101, fontFamily: _kFontFam);'
  ].join('\n');
  assert.deepStrictEqual(icons.parseIconMap(src), { almond: 0x100, apple_jam: 0x101 });
  assert.ok(icons.mapMatchesFont({ almond: 0x100, apple_jam: 0x101 }, { 32: true, 256: true, 257: true }));
  assert.ok(!icons.mapMatchesFont({ almond: 0x100 }, { 256: true, 257: true }));
});

test('ttfCodepoints reads a real font when available', function (t) {
  var file = process.env.KO_FONT;
  if (!file || !fs.existsSync(file)) return t.skip('set KO_FONT to a TrueType file');
  var buf = fs.readFileSync(file);
  var points = icons.ttfCodepoints(buf.buffer.slice(buf.byteOffset, buf.byteOffset + buf.length));
  assert.ok(Object.keys(points).length > 10);
});
