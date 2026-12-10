// KitchenOwl item icons. The artwork is by Icons8 and may not be redistributed, so nothing of it
// is part of this app: the icon font is loaded from the user's own KitchenOwl server, and the
// name -> glyph map from KitchenOwl's source (item_icons.dart) for the server's version. The
// settings page turns the glyphs into small bitmaps for the watch.

var MAP_URL = 'https://raw.githubusercontent.com/TomBursch/kitchenowl/{ref}/kitchenowl/lib/item_icons.dart';

// Set of code points mapped by a TrueType font's cmap table (formats 4 and 12)
function ttfCodepoints(buffer) {
  var d = new DataView(buffer);
  var numTables = d.getUint16(4);
  var offset = -1;
  for (var i = 0; i < numTables; i++) {
    var rec = 12 + 16 * i;
    var tag = String.fromCharCode(d.getUint8(rec), d.getUint8(rec + 1), d.getUint8(rec + 2), d.getUint8(rec + 3));
    if (tag === 'cmap') { offset = d.getUint32(rec + 8); break; }
  }
  if (offset < 0) throw new Error('Font has no cmap table');
  var points = {};
  var count = d.getUint16(offset + 2);
  for (var t = 0; t < count; t++) {
    var at = offset + d.getUint32(offset + 4 + 8 * t + 4);
    var format = d.getUint16(at);
    if (format === 4) {
      var segs = d.getUint16(at + 6) / 2;
      for (var s = 0; s < segs; s++) {
        var end = d.getUint16(at + 14 + 2 * s);
        var start = d.getUint16(at + 16 + 2 * segs + 2 * s);
        if (start === 0xFFFF) continue;
        for (var cp = start; cp <= end; cp++) points[cp] = true;
      }
    } else if (format === 12) {
      var groups = d.getUint32(at + 12);
      for (var g = 0; g < groups; g++) {
        var gs = d.getUint32(at + 16 + 12 * g);
        var ge = d.getUint32(at + 20 + 12 * g);
        for (var c = gs; c <= ge; c++) points[c] = true;
      }
    }
  }
  return points;
}

// {icon name: code point} from KitchenOwl's generated item_icons.dart
function parseIconMap(source) {
  var consts = {};
  var re = /static const IconData (\w+)\s*=\s*IconData\(\s*(0x[0-9a-fA-F]+|\d+)/g;
  var m;
  while ((m = re.exec(source))) consts[m[1]] = parseInt(m[2]);
  var map = {};
  var entry = /"([^"]+)"\s*:\s*(\w+)\s*,/g;
  while ((m = entry.exec(source))) {
    if (consts[m[2]] !== undefined) map[m[1]] = consts[m[2]];
  }
  return map;
}

// True when the map names exactly the glyphs in the font. Code points are assigned in
// alphabetical order, so a map from another KitchenOwl version would show wrong icons.
function mapMatchesFont(map, fontPoints) {
  var inFont = Object.keys(fontPoints).filter(function (cp) { return +cp >= 0x100; });
  var inMap = {};
  Object.keys(map).forEach(function (k) { inMap[map[k]] = true; });
  var mapPoints = Object.keys(inMap);
  if (!mapPoints.length || mapPoints.length !== inFont.length) return false;
  for (var i = 0; i < inFont.length; i++) if (!inMap[inFont[i]]) return false;
  return true;
}

// Newer KitchenOwl builds have hashed asset names; precache_manifest.json lists them
function findFontUrl(client) {
  var base = client.server + '/';
  return client.fetchAsset(base + 'precache_manifest.json', false).then(function (text) {
    var manifest = JSON.parse(text);
    var entries = (manifest && manifest.entries) || [];
    for (var i = 0; i < entries.length; i++) {
      if (/(^|\/)assets\/fonts\/Items(\.[0-9a-f]+)?\.ttf$/.test(entries[i].url)) return base + entries[i].url;
    }
    return base + 'assets/fonts/Items.ttf';
  }, function () {
    return base + 'assets/fonts/Items.ttf';
  });
}

function serverVersion(client) {
  return client.fetchAsset(client.server + '/version.json', false).then(function (text) {
    var v = JSON.parse(text).version;
    return v ? String(v) : null;
  }, function () { return null; });
}

// Loads font and map and checks they belong together.
// Resolves {font: ArrayBuffer, map: {name: cp}, version}; rejects with a readable message.
function load(client, fetchText) {
  var font, points, version;
  return findFontUrl(client)
    .then(function (url) { return client.fetchAsset(url, true); })
    .then(function (buffer) {
      font = buffer;
      points = ttfCodepoints(buffer);
      return serverVersion(client);
    })
    .then(function (v) {
      version = v;
      var refs = v ? ['v' + v, 'main'] : ['main'];
      var tryRef = function (i) {
        if (i >= refs.length) {
          throw new Error('The icon map does not match your KitchenOwl version' + (v ? ' (' + v + ')' : ''));
        }
        return fetchText(MAP_URL.replace('{ref}', refs[i])).then(function (source) {
          var map = parseIconMap(source);
          if (mapMatchesFont(map, points)) return map;
          return tryRef(i + 1);
        }, function () { return tryRef(i + 1); });
      };
      return tryRef(0);
    })
    .then(function (map) {
      return { font: font, map: map, version: version };
    });
}

// --- base64 (PebbleKit JS has no btoa/atob everywhere) ---

var B64 = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/';

function toBase64(bytes) {
  var out = '';
  for (var i = 0; i < bytes.length; i += 3) {
    var n = (bytes[i] << 16) | ((bytes[i + 1] || 0) << 8) | (bytes[i + 2] || 0);
    out += B64[(n >> 18) & 63] + B64[(n >> 12) & 63] +
      (i + 1 < bytes.length ? B64[(n >> 6) & 63] : '=') +
      (i + 2 < bytes.length ? B64[n & 63] : '=');
  }
  return out;
}

function fromBase64(str) {
  var clean = String(str).replace(/[^A-Za-z0-9+/]/g, '');
  var bytes = [];
  for (var i = 0; i < clean.length; i += 4) {
    var n = (B64.indexOf(clean[i]) << 18) | (B64.indexOf(clean[i + 1]) << 12) |
      ((B64.indexOf(clean[i + 2]) & 63) << 6) | (B64.indexOf(clean[i + 3]) & 63);
    bytes.push((n >> 16) & 255);
    if (clean[i + 2] !== undefined) bytes.push((n >> 8) & 255);
    if (clean[i + 3] !== undefined) bytes.push(n & 255);
  }
  return bytes;
}

module.exports = {
  ttfCodepoints: ttfCodepoints,
  parseIconMap: parseIconMap,
  mapMatchesFont: mapMatchesFont,
  load: load,
  toBase64: toBase64,
  fromBase64: fromBase64
};
