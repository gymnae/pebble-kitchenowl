// Turns a dictated phrase into shopping list items:
// "2 litres of milk, eggs and bread." -> [{name: "Milk", desc: "2 litres"}, {name: "Eggs"}, {name: "Bread"}]

var UNITS = [
  'x', 'g', 'gr', 'gram', 'grams', 'gramm', 'kg', 'kilo', 'kilos', 'kilogram', 'kilograms', 'kilogramm',
  'mg', 'ml', 'l', 'litre', 'litres', 'liter', 'liters', 'cl', 'dl',
  'lb', 'lbs', 'pound', 'pounds', 'oz', 'ounce', 'ounces',
  'pc', 'pcs', 'piece', 'pieces', 'stück', 'stk',
  'pack', 'packs', 'packet', 'packets', 'package', 'packages', 'packung', 'packungen', 'pkg',
  'can', 'cans', 'dose', 'dosen', 'bottle', 'bottles', 'flasche', 'flaschen',
  'bag', 'bags', 'tüte', 'tüten', 'box', 'boxes', 'jar', 'jars', 'glas', 'gläser',
  'bunch', 'bunches', 'bund', 'dozen', 'cup', 'cups', 'tbsp', 'tsp'
];

var NUMBER_WORDS = {
  one: 1, two: 2, three: 3, four: 4, five: 5, six: 6, seven: 7, eight: 8, nine: 9, ten: 10, twelve: 12,
  a: 1, an: 1,
  ein: 1, eine: 1, einen: 1, zwei: 2, drei: 3, vier: 4, fünf: 5, sechs: 6, sieben: 7, acht: 8,
  neun: 9, zehn: 10, zwölf: 12
};

var SEPARATORS = /\s*(?:,|;|\s+and\s+|\s+und\s+|\s+&\s+|\s+plus\s+|\s+sowie\s+)\s*/i;
var FILLER = /^(?:of|von|vom)\s+/i;
var unitPattern = '(?:' + UNITS.map(function (u) { return u.replace(/[.*+?^${}()|[\]\\]/g, '\\$&'); }).join('|') + ')';
var NUMBER = '(\\d+(?:[.,]\\d+)?)';
var LEADING = new RegExp('^' + NUMBER + '\\s*(' + unitPattern + ')?\\.?\\s+(.+)$', 'i');
var TRAILING = new RegExp('^(.+?)\\s+' + NUMBER + '\\s*(' + unitPattern + ')?\\.?$', 'i');

function capitalize(s) {
  return s ? s.charAt(0).toUpperCase() + s.slice(1) : s;
}

function amount(number, unit) {
  return number + (unit ? (unit.length <= 2 ? '' : ' ') + unit : '');
}

function parseOne(text) {
  var t = text.trim().replace(/[.!?]+$/, '').trim();
  if (!t) return null;
  // Spelled-out leading number: "two apples"
  var first = t.split(/\s+/)[0].toLowerCase();
  if (NUMBER_WORDS[first] !== undefined && t.split(/\s+/).length > 1) {
    t = NUMBER_WORDS[first] + t.slice(first.length);
  }
  var m = LEADING.exec(t);
  if (m) {
    var rest = m[3].replace(FILLER, '');
    // "1 milk" -> just "Milk": a lone 1 from "a/an" isn't worth a description
    var desc = (m[1] === '1' && !m[2]) ? '' : amount(m[1], m[2]);
    return { name: capitalize(rest.trim()), desc: desc };
  }
  m = TRAILING.exec(t);
  if (m) {
    return { name: capitalize(m[1].trim()), desc: amount(m[2], m[3]) };
  }
  return { name: capitalize(t), desc: '' };
}

function parse(text, split) {
  var parts = split === false ? [text] : String(text || '').split(SEPARATORS);
  var out = [];
  parts.forEach(function (p) {
    var item = parseOne(p);
    if (item && item.name) out.push(item);
  });
  return out;
}

module.exports = { parse: parse, parseOne: parseOne };
