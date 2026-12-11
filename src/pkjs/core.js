// Phone-side logic: answers the watch and the settings page. Has no direct dependency on the
// Pebble global, so it can be tested in Node (see test/).

var kitchenowl = require('./kitchenowl');
var protocol = require('./protocol');
var voice = require('./voice');
var icons = require('./icons');

var Cmd = protocol.Cmd;
var Kind = protocol.Kind;
var Status = protocol.Status;

var DEVICE_NAME = 'Pebble watch';
// textScale, iconScale: 0 small, 1 medium, 2 large
var DEFAULT_SETTINGS = { orderBy: 1, recentCount: 12, splitVoice: true, icons: true, textScale: 1, iconScale: 1 };
// Every icon size a watch can ask for (see s_icon_sizes in src/c/ui.c)
var ICON_SIZES = [20, 24, 28, 32, 36];

// env: {storage: {getItem, setItem, removeItem}, transport, send(dict, ack, nack), log}
function Core(env) {
  this.env = env;
  this.queue = new protocol.MessageQueue(env.send);
  this.iconSize = 0;
  this.sentIcons = {};      // code points already sent to the watch in this session
  this.recent = [];         // recently removed items from the last refresh
  this.refreshTimer = null;
}

// --- Storage ---

Core.prototype.load = function (key, fallback) {
  try {
    var v = this.env.storage.getItem(key);
    return v ? JSON.parse(v) : fallback;
  } catch (e) {
    return fallback;
  }
};

Core.prototype.save = function (key, value) {
  if (value === undefined || value === null) this.env.storage.removeItem(key);
  else this.env.storage.setItem(key, JSON.stringify(value));
};

Core.prototype.config = function () {
  var c = this.load('ko_config', {});
  c.settings = Object.assign({}, DEFAULT_SETTINGS, c.settings || {});
  return c;
};

Core.prototype.saveConfig = function (c) {
  this.save('ko_config', c);
};

Core.prototype.client = function () {
  var c = this.config();
  if (!c.server || !c.token) return null;
  return new kitchenowl.Client(c.server, c.token, this.env.transport);
};

Core.prototype.log = function (msg) {
  if (this.env.log) this.env.log(msg);
};

// --- Sending to the watch ---

Core.prototype.status = function (status, text, listName) {
  var msg = { Status: status };
  if (text) msg.Text = protocol.truncateUtf8(text, protocol.MESSAGE_LEN - 1);
  if (listName !== undefined) msg.ListName = protocol.truncateUtf8(listName, protocol.LIST_NAME_LEN - 1);
  this.queue.push([msg]);
};

Core.prototype.info = function (text) {
  this.status(Status.INFO, text);
};

Core.prototype.sendEntries = function (kind, entries) {
  this.queue.clearKind(kind);
  var max = kind === Kind.ITEMS ? protocol.MAX_ITEMS : protocol.MAX_PICKS;
  this.queue.push(protocol.encodeChunks(kind, entries, max));
  this.sendIcons(entries.slice(0, max));
};

Core.prototype.iconMap = function () {
  return this.config().settings.icons ? this.load('ko_icon_map', null) : null;
};

Core.prototype.iconFor = function (item) {
  var map = this.iconMap();
  return (map && item && item.icon && map[item.icon]) || 0;
};

// Sends the bitmaps of the entries' icons that the watch does not have yet
Core.prototype.sendIcons = function (entries) {
  if (!this.iconSize) return;
  var bitmaps = this.load('ko_icons_' + this.iconSize, null);
  if (!bitmaps) return;
  var self = this;
  var todo = [];
  entries.forEach(function (e) {
    if (e.icon && !self.sentIcons[e.icon] && bitmaps[e.icon]) {
      self.sentIcons[e.icon] = true;
      todo.push({ cp: e.icon, rows: icons.fromBase64(bitmaps[e.icon]) });
    }
  });
  if (todo.length) this.queue.push(protocol.encodeIcons(this.iconSize, todo));
};

Core.prototype.errorText = function (err) {
  if (err && err.kind === 'auth') return 'Login expired. Reconnect in the settings';
  if (err && (err.kind === 'network' || err.kind === 'timeout')) return 'KitchenOwl not reachable';
  return (err && err.message) || 'Something went wrong';
};

// --- Watch requests ---

Core.prototype.onReady = function () {
  this.sentIcons = {};
  // Any message tells the watch that PebbleKit JS is running
  this.queue.push([this.scalesMessage({ Status: Status.INFO })]);
};

// Adds the text and icon size from the settings to a message for the watch
Core.prototype.scalesMessage = function (msg) {
  var s = this.config().settings;
  msg.TextScale = s.textScale | 0;
  msg.IconScale = s.iconScale | 0;
  return msg;
};

Core.prototype.onAppMessage = function (p) {
  switch (p.Cmd) {
    case Cmd.REFRESH:
      if (p.IconSize && p.IconSize !== this.iconSize) {
        // The watch dropped its icons when the size changed
        this.iconSize = p.IconSize;
        this.sentIcons = {};
      }
      return this.refresh();
    case Cmd.ADD:
      return this.add(p.ItemName, p.ItemDesc, !!p.Voice);
    case Cmd.TICK:
      return this.tick(p.ItemId);
    case Cmd.SET_DESC:
      return this.setDesc(p.ItemId, p.ItemDesc);
    case Cmd.GET_PICKS:
      return this.picks(p.Kind);
    case Cmd.SELECT_LIST:
      return this.selectList(p.ItemId);
  }
};

Core.prototype.refresh = function () {
  var self = this;
  var c = self.config();
  var client = self.client();
  if (!client) {
    self.status(Status.NOT_CONFIGURED);
    return Promise.resolve();
  }
  if (!c.householdId || !c.listId) {
    self.status(Status.NO_LIST);
    return Promise.resolve();
  }
  return client.shoppingLists(c.householdId, c.settings.recentCount, c.settings.orderBy).then(function (lists) {
    var list = null;
    (lists || []).forEach(function (l) { if (l.id === c.listId) list = l; });
    if (!list) {
      c.listId = null;
      self.saveConfig(c);
      self.status(Status.NO_LIST, null, '');
      return;
    }
    if (list.name !== c.listName) {
      c.listName = list.name;
      self.saveConfig(c);
    }
    self.recent = list.recentItems || [];
    self.status(Status.OK, null, list.name);
    self.sendEntries(Kind.ITEMS, (list.items || []).map(function (i) {
      return { id: i.id, icon: self.iconFor(i), name: i.name, desc: i.description };
    }));
  }, function (err) {
    self.log('Refresh failed: ' + (err && err.message));
    self.status(Status.ERROR, self.errorText(err));
  });
};

// Refresh shortly after the last change, so several quick changes cause one refresh
Core.prototype.refreshSoon = function () {
  var self = this;
  if (self.refreshTimer) clearTimeout(self.refreshTimer);
  self.refreshTimer = setTimeout(function () {
    self.refreshTimer = null;
    self.refresh();
  }, 600);
};

Core.prototype.add = function (name, desc, fromVoice) {
  var self = this;
  var c = self.config();
  var client = self.client();
  if (!client || !c.listId) {
    self.info('Set up KitchenOwl in the settings');
    return Promise.resolve();
  }
  // Only dictated text is split and searched for amounts; picked names are used as they are
  var items = fromVoice ? voice.parse(name, c.settings.splitVoice) : [];
  if (!items.length) items = [{ name: String(name || '').trim(), desc: desc || '' }];
  if (desc) items.forEach(function (i) { if (!i.desc) i.desc = desc; });
  items = items.filter(function (i) { return i.name; });

  var chain = Promise.resolve();
  var added = [];
  items.forEach(function (it) {
    chain = chain.then(function () {
      return client.addItem(c.listId, it.name, it.desc).then(function (item) {
        added.push(it.name);
        // An item already on the list keeps its old description: set the new one
        if (it.desc && item && item.id) return client.setDescription(c.listId, item.id, it.desc);
      });
    });
  });
  return chain.then(function () {
    if (added.length) self.info('Added ' + added.join(', '));
    self.refreshSoon();
  }, function (err) {
    self.info(self.errorText(err));
    self.refreshSoon();
  });
};

Core.prototype.tick = function (itemId) {
  var self = this;
  var c = self.config();
  var client = self.client();
  if (!client || !c.listId) return Promise.resolve();
  return client.removeItem(c.listId, itemId).then(function () {
    self.refreshSoon();
  }, function (err) {
    self.info(self.errorText(err));
    self.refreshSoon();
  });
};

Core.prototype.setDesc = function (itemId, desc) {
  var self = this;
  var c = self.config();
  var client = self.client();
  if (!client || !c.listId) return Promise.resolve();
  return client.setDescription(c.listId, itemId, desc || '').then(function () {
    self.refreshSoon();
  }, function (err) {
    self.info(self.errorText(err));
    self.refreshSoon();
  });
};

Core.prototype.picks = function (kind) {
  var self = this;
  var c = self.config();
  var client = self.client();
  if (!client) {
    self.sendEntries(kind, []);
    return Promise.resolve();
  }
  var toEntry = function (i) {
    return { id: i.id, icon: self.iconFor(i), name: i.name, desc: i.description || '' };
  };
  var p;
  if (kind === Kind.SUGGESTED) {
    p = client.suggestedItems(c.listId).then(function (items) {
      return (items || []).map(function (i) { return { id: i.id, icon: self.iconFor(i), name: i.name, desc: '' }; });
    });
  } else if (kind === Kind.RECENT) {
    p = (self.recent.length ? Promise.resolve(self.recent)
      : client.shoppingLists(c.householdId, c.settings.recentCount).then(function (lists) {
        var l = (lists || []).filter(function (x) { return x.id === c.listId; })[0];
        return (l && l.recentItems) || [];
      })).then(function (items) { return items.map(toEntry); });
  } else {
    p = self.loadHouseholds(client).then(function (households) {
      var out = [];
      households.forEach(function (h) {
        h.lists.forEach(function (l) { out.push({ id: l.id, icon: 0, name: l.name, desc: h.name }); });
      });
      return out;
    });
  }
  return p.then(function (entries) {
    self.sendEntries(kind, entries);
  }, function (err) {
    self.sendEntries(kind, []);
    self.info(self.errorText(err));
  });
};

Core.prototype.selectList = function (listId) {
  var c = this.config();
  var households = this.load('ko_households', []);
  for (var i = 0; i < households.length; i++) {
    for (var j = 0; j < households[i].lists.length; j++) {
      if (households[i].lists[j].id === listId) {
        c.householdId = households[i].id;
        c.listId = listId;
        c.listName = households[i].lists[j].name;
        this.saveConfig(c);
        return this.refresh();
      }
    }
  }
  return this.refresh();
};

// [{id, name, lists: [{id, name}]}], cached for the settings page and list picker
Core.prototype.loadHouseholds = function (client) {
  var self = this;
  return client.households().then(function (hs) {
    return Promise.all((hs || []).map(function (h) {
      return client.shoppingLists(h.id, 1).then(function (lists) {
        return {
          id: h.id,
          name: h.name,
          lists: (lists || []).map(function (l) { return { id: l.id, name: l.name }; })
        };
      });
    }));
  }).then(function (households) {
    self.save('ko_households', households);
    return households;
  });
};

// --- Settings page ---

Core.prototype.pageState = function (error) {
  var c = this.config();
  var bitmaps = this.load('ko_icons_24', null);
  var map = this.load('ko_icon_map', null);
  return {
    connected: !!(c.server && c.token),
    server: c.server || '',
    username: c.username || '',
    households: this.load('ko_households', []),
    householdId: c.householdId || null,
    listId: c.listId || null,
    settings: c.settings,
    icons: {
      count: map ? Object.keys(map).length : 0,
      rendered: bitmaps ? Object.keys(bitmaps).length : 0,
      version: this.load('ko_icon_version', null),
      error: this.load('ko_icon_error', null),
      // Rendered sizes that are missing, e.g. after an update added new sizes
      missing: bitmaps ? ICON_SIZES.filter(function (size) { return !this.load('ko_icons_' + size, null); }, this) : []
    },
    error: error || null
  };
};

Core.prototype.afterConnect = function (client, username) {
  var self = this;
  var c = self.config();
  return self.loadHouseholds(client).then(function (households) {
    // Pick the first list if there is exactly one household with lists
    var c2 = self.config();
    if (!c2.listId && households.length === 1 && households[0].lists.length) {
      c2.householdId = households[0].id;
      c2.listId = households[0].lists[0].id;
      c2.listName = households[0].lists[0].name;
    }
    c2.username = username || c.username;
    self.saveConfig(c2);
    self.refresh();
    return self.pageState();
  });
};

Core.prototype.onPageMessage = function (msg) {
  var self = this;
  var fail = function (err) {
    return self.pageState(self.errorText(err) === 'Login expired. Reconnect in the settings' && msg.type === 'login'
      ? 'Wrong username or password' : (err && err.message) || String(err));
  };
  msg = msg || {};
  switch (msg.type) {
    case 'state':
      return Promise.resolve(self.pageState());

    case 'login': {
      var server = kitchenowl.normalizeServer(msg.server);
      if (!server || !msg.username || !msg.password) {
        return Promise.resolve(self.pageState('Please fill in all fields'));
      }
      var client = new kitchenowl.Client(server, null, self.env.transport);
      return client.loginForLongLivedToken(msg.username, msg.password, DEVICE_NAME).then(function (token) {
        self.saveConfig({ server: server, token: token, username: msg.username, settings: self.config().settings });
        return self.afterConnect(new kitchenowl.Client(server, token, self.env.transport), msg.username);
      }).catch(fail);
    }

    case 'token': {
      var s = kitchenowl.normalizeServer(msg.server);
      var t = String(msg.token || '').trim();
      if (!s || !t) return Promise.resolve(self.pageState('Please fill in all fields'));
      var tc = new kitchenowl.Client(s, t, self.env.transport);
      return tc.user().then(function (user) {
        var name = (user && (user.username || user.name)) || '';
        self.saveConfig({ server: s, token: t, username: name, settings: self.config().settings });
        return self.afterConnect(tc, name);
      }).catch(fail);
    }

    case 'reload': {
      var rc = self.client();
      if (!rc) return Promise.resolve(self.pageState());
      return self.loadHouseholds(rc).then(function () { return self.pageState(); }).catch(fail);
    }

    case 'select': {
      var c = self.config();
      c.householdId = msg.householdId;
      c.listId = msg.listId;
      var hs = self.load('ko_households', []);
      hs.forEach(function (h) {
        h.lists.forEach(function (l) { if (l.id === msg.listId) c.listName = l.name; });
      });
      self.saveConfig(c);
      self.refresh();
      return Promise.resolve(self.pageState());
    }

    case 'settings': {
      var cs = self.config();
      cs.settings = Object.assign({}, cs.settings, msg.settings || {});
      self.saveConfig(cs);
      self.sentIcons = {};
      self.queue.push([self.scalesMessage({})]);
      self.refresh();
      return Promise.resolve(self.pageState());
    }

    case 'logout': {
      var lc = self.client();
      var done = function () {
        self.save('ko_config', { settings: self.config().settings });
        self.save('ko_households', null);
        self.recent = [];
        self.status(Status.NOT_CONFIGURED, null, '');
        return self.pageState();
      };
      return lc ? lc.logout().then(done, done) : Promise.resolve(done());
    }

    case 'iconSource': {
      // The page renders the glyphs; it gets the font as base64 and the code points to draw
      var ic = self.client();
      if (!ic) return Promise.resolve({ error: 'Not connected' });
      var fetchText = function (url) {
        return self.env.transport('GET', url, {}, undefined, false).then(function (res) {
          if (res.status !== 200) throw new Error('HTTP ' + res.status);
          return res.body;
        });
      };
      return icons.load(ic, fetchText).then(function (r) {
        self.save('ko_icon_map', r.map);
        self.save('ko_icon_version', r.version);
        self.save('ko_icon_error', null);
        var cps = {};
        Object.keys(r.map).forEach(function (k) { cps[r.map[k]] = true; });
        return {
          font: icons.toBase64(new Uint8Array(r.font)),
          codepoints: Object.keys(cps).map(Number),
          sizes: ICON_SIZES
        };
      }, function (err) {
        var text = (err && err.message) || String(err);
        self.save('ko_icon_error', text);
        return { error: text };
      });
    }

    case 'iconBitmaps': {
      // {sizes: {"24": {cp: base64 rows}, "28": {...}}}
      var sizes = msg.sizes || {};
      Object.keys(sizes).forEach(function (size) { self.save('ko_icons_' + size, sizes[size]); });
      self.sentIcons = {};
      self.refresh();
      return Promise.resolve(self.pageState());
    }

    default:
      return Promise.resolve({ error: 'Unknown request' });
  }
};

module.exports = { Core: Core, DEFAULT_SETTINGS: DEFAULT_SETTINGS };
