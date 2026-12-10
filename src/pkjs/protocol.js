// Message layout shared with src/c/app.h

var Cmd = { REFRESH: 1, ADD: 2, TICK: 3, SET_DESC: 4, GET_PICKS: 5, SELECT_LIST: 6 };
var Kind = { ITEMS: 0, SUGGESTED: 1, RECENT: 2, LISTS: 3 };
var Status = { OK: 0, NOT_CONFIGURED: 1, ERROR: 2, NO_LIST: 3, LOADING: 4, INFO: 5 };

// Byte limits on the watch, including the terminating zero
var NAME_LEN = 40;
var DESC_LEN = 24;
var LIST_NAME_LEN = 32;
var MESSAGE_LEN = 64;
var MAX_ITEMS = 80;
var MAX_PICKS = 40;
var CHUNK_BYTES = 900;

var RECORD_SEP = '\x1e';
var FIELD_SEP = '\x1f';

function utf8Length(str) {
  var n = 0;
  for (var i = 0; i < str.length; i++) {
    var c = str.charCodeAt(i);
    if (c < 0x80) n += 1;
    else if (c < 0x800) n += 2;
    else if (c >= 0xD800 && c <= 0xDBFF) { n += 4; i++; }
    else n += 3;
  }
  return n;
}

// Shortens str to at most maxBytes of UTF-8 without splitting a character; adds "…" if cut
function truncateUtf8(str, maxBytes) {
  str = String(str == null ? '' : str);
  if (utf8Length(str) <= maxBytes) return str;
  var budget = maxBytes - 3;  // the ellipsis takes 3 bytes
  var out = '';
  var n = 0;
  for (var i = 0; i < str.length; i++) {
    var c = str.charCodeAt(i);
    var ch = str[i];
    var size = c < 0x80 ? 1 : c < 0x800 ? 2 : 3;
    if (c >= 0xD800 && c <= 0xDBFF) { ch = str.substr(i, 2); size = 4; }
    if (n + size > budget) break;
    out += ch;
    n += size;
    i += ch.length - 1;
  }
  return out.replace(/\s+$/, '') + '…';
}

function clean(str) {
  return String(str == null ? '' : str).replace(/[\x1e\x1f\n\r\t]+/g, ' ').trim();
}

// entries: [{id, icon, name, desc}] -> [{Kind, Count, Index, Text}, ...]
function encodeChunks(kind, entries, max) {
  var list = entries.slice(0, max);
  var messages = [];
  var text = '';
  var start = 0;
  var bytes = 0;
  for (var i = 0; i < list.length; i++) {
    var e = list[i];
    var record = String(e.id | 0) + FIELD_SEP + String(e.icon | 0) + FIELD_SEP +
      truncateUtf8(clean(e.name), NAME_LEN - 1) + FIELD_SEP +
      truncateUtf8(clean(e.desc), DESC_LEN - 1) + RECORD_SEP;
    var size = utf8Length(record);
    if (bytes + size > CHUNK_BYTES && text) {
      messages.push({ Kind: kind, Count: list.length, Index: start, Text: text });
      text = '';
      bytes = 0;
      start = i;
    }
    text += record;
    bytes += size;
  }
  messages.push({ Kind: kind, Count: list.length, Index: start, Text: text });
  return messages;
}

// icons: [{cp, rows: [bytes]}], all of one size -> [{IconData: [...]}, ...]
function encodeIcons(size, icons) {
  var stride = Math.ceil(size / 8);
  var record = 2 + stride * size;
  var perMessage = Math.max(1, Math.floor((CHUNK_BYTES - 1) / record));
  var messages = [];
  for (var i = 0; i < icons.length; i += perMessage) {
    var data = [size];
    icons.slice(i, i + perMessage).forEach(function (icon) {
      data.push(icon.cp & 0xff, (icon.cp >> 8) & 0xff);
      for (var b = 0; b < stride * size; b++) data.push(icon.rows[b] | 0);
    });
    messages.push({ IconData: data });
  }
  return messages;
}

// Sends messages one after another; each waits for the previous ACK. Retries a few times.
function MessageQueue(send) {
  this.send = send;  // function(dict, onAck, onNack)
  this.queue = [];
  this.busy = false;
}

MessageQueue.prototype.push = function (messages) {
  var self = this;
  messages.forEach(function (m) { self.queue.push({ msg: m, tries: 0 }); });
  this.next();
};

MessageQueue.prototype.clearKind = function (kind) {
  // Drop queued chunks of an older transfer of the same kind
  this.queue = this.queue.filter(function (q) { return q.msg.Kind !== kind; });
};

MessageQueue.prototype.next = function () {
  var self = this;
  if (self.busy || !self.queue.length) return;
  self.busy = true;
  var item = self.queue[0];
  self.send(item.msg, function () {
    self.queue.shift();
    self.busy = false;
    self.next();
  }, function () {
    self.busy = false;
    if (++item.tries >= 4) {
      console.log('Dropping message after 4 attempts');
      self.queue.shift();
    }
    setTimeout(function () { self.next(); }, 300 * item.tries);
  });
};

module.exports = {
  Cmd: Cmd,
  Kind: Kind,
  Status: Status,
  NAME_LEN: NAME_LEN,
  DESC_LEN: DESC_LEN,
  LIST_NAME_LEN: LIST_NAME_LEN,
  MESSAGE_LEN: MESSAGE_LEN,
  MAX_ITEMS: MAX_ITEMS,
  MAX_PICKS: MAX_PICKS,
  utf8Length: utf8Length,
  truncateUtf8: truncateUtf8,
  encodeChunks: encodeChunks,
  encodeIcons: encodeIcons,
  MessageQueue: MessageQueue
};
