// Minimal KitchenOwl API client. ES5 + Promise so it runs in PebbleKit JS and in Node tests.
// The transport is injectable: transport(method, url, headers, body, binary) -> Promise<{status, body}>

var TIMEOUT_MS = 15000;

function xhrTransport(method, url, headers, body, binary) {
  return new Promise(function (resolve, reject) {
    var xhr = new XMLHttpRequest();
    var done = false;
    // PebbleKit JS's XMLHttpRequest has no timeout property
    var timer = setTimeout(function () {
      if (done) return;
      done = true;
      try { xhr.abort(); } catch (e) { /* ignore */ }
      reject(new ApiError('timeout', 0, 'Server did not answer'));
    }, TIMEOUT_MS);
    xhr.open(method, url, true);
    if (binary) xhr.responseType = 'arraybuffer';
    Object.keys(headers).forEach(function (k) { xhr.setRequestHeader(k, headers[k]); });
    xhr.onload = function () {
      if (done) return;
      done = true;
      clearTimeout(timer);
      resolve({ status: xhr.status, body: binary ? xhr.response : xhr.responseText });
    };
    xhr.onerror = function () {
      if (done) return;
      done = true;
      clearTimeout(timer);
      reject(new ApiError('network', 0, 'Server not reachable'));
    };
    xhr.send(body === undefined ? null : body);
  });
}

function ApiError(kind, status, message) {
  this.kind = kind;       // 'network' | 'timeout' | 'auth' | 'http'
  this.status = status;
  this.message = message;
}
ApiError.prototype = Object.create(Error.prototype);
ApiError.prototype.name = 'ApiError';

// "kitchen.example.com/" -> "https://kitchen.example.com"; also drops a trailing /api
function normalizeServer(input) {
  var s = String(input || '').trim();
  if (!s) return '';
  if (!/^https?:\/\//i.test(s)) s = 'https://' + s;
  s = s.replace(/\/+$/, '').replace(/\/api$/i, '');
  return s;
}

function Client(server, token, transport) {
  this.server = normalizeServer(server);
  this.token = token || null;
  this.transport = transport || xhrTransport;
}

Client.prototype.request = function (method, path, body, token) {
  var headers = { 'Accept': 'application/json' };
  var auth = token || this.token;
  if (auth) headers.Authorization = 'Bearer ' + auth;
  var payload;
  if (body !== undefined) {
    headers['Content-Type'] = 'application/json';
    payload = JSON.stringify(body);
  }
  return this.transport(method, this.server + '/api' + path, headers, payload, false).then(function (res) {
    var data = null;
    try { data = res.body ? JSON.parse(res.body) : null; } catch (e) { data = null; }
    if (res.status === 401 || res.status === 403 || res.status === 422) {
      throw new ApiError('auth', res.status, (data && data.msg) || 'Not authorized');
    }
    if (res.status < 200 || res.status >= 300) {
      throw new ApiError('http', res.status, (data && data.msg) || ('Server error ' + res.status));
    }
    return data;
  });
};

// GET a file outside /api (web assets). binary: ArrayBuffer instead of text
Client.prototype.fetchAsset = function (url, binary) {
  return this.transport('GET', url, {}, undefined, binary).then(function (res) {
    if (res.status < 200 || res.status >= 300) {
      throw new ApiError('http', res.status, 'Could not load ' + url + ' (' + res.status + ')');
    }
    return res.body;
  });
};

// Logs in with a password, creates a long-lived token and ends the temporary session again,
// so only the long-lived token (revocable in KitchenOwl's settings) is kept.
Client.prototype.loginForLongLivedToken = function (username, password, deviceName) {
  var self = this;
  var access;
  return self.request('POST', '/auth', { username: username, password: password, device: deviceName })
    .then(function (res) {
      if (!res || !res.access_token) throw new ApiError('auth', 401, 'Login failed');
      access = res.access_token;
      return self.request('POST', '/auth/llt', { device: deviceName }, access);
    })
    .then(function (res) {
      if (!res || !res.longlived_token) throw new ApiError('http', 500, 'No token received');
      var llt = res.longlived_token;
      return self.request('DELETE', '/auth', undefined, access)
        .then(function () { return llt; }, function () { return llt; });
    });
};

// Revokes the token this client uses
Client.prototype.logout = function () {
  return this.request('DELETE', '/auth');
};

Client.prototype.user = function () {
  return this.request('GET', '/user');
};

Client.prototype.households = function () {
  return this.request('GET', '/household');
};

// Lists of a household, each with its items and recently removed items
Client.prototype.shoppingLists = function (householdId, recentLimit, orderBy) {
  var q = '?recent_limit=' + (recentLimit || 9) + (orderBy ? '&orderby=' + orderBy : '');
  return this.request('GET', '/household/' + householdId + '/shoppinglist' + q);
};

Client.prototype.suggestedItems = function (listId) {
  return this.request('GET', '/shoppinglist/' + listId + '/suggested-items');
};

Client.prototype.addItem = function (listId, name, description) {
  var body = { name: name };
  if (description) body.description = description;
  return this.request('POST', '/shoppinglist/' + listId + '/add-item-by-name', body);
};

Client.prototype.removeItem = function (listId, itemId) {
  return this.request('DELETE', '/shoppinglist/' + listId + '/item', { item_id: itemId });
};

Client.prototype.setDescription = function (listId, itemId, description) {
  return this.request('POST', '/shoppinglist/' + listId + '/item/' + itemId, { description: description || '' });
};

module.exports = {
  Client: Client,
  ApiError: ApiError,
  normalizeServer: normalizeServer,
  xhrTransport: xhrTransport
};
