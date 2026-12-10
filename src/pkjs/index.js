// PebbleKit JS entry point: connects the Pebble app's events to core.js

var Core = require('./core').Core;
var kitchenowl = require('./kitchenowl');

var core = new Core({
  storage: localStorage,
  transport: kitchenowl.xhrTransport,
  log: function (msg) { console.log(msg); },
  send: function (dict, ack, nack) {
    Pebble.sendAppMessage(dict, ack, function (e) {
      console.log('AppMessage failed: ' + JSON.stringify(e && e.error));
      nack();
    });
  }
});

Pebble.addEventListener('ready', function () {
  core.onReady();
});

Pebble.addEventListener('appmessage', function (e) {
  core.onAppMessage(e.payload || {});
});

// Messages from the bundled settings page (configPage in package.json)
Pebble.addEventListener('configmessage', function (e) {
  var message = e.data !== undefined ? e.data : e.message;
  if (typeof message === 'string') {
    try { message = JSON.parse(message); } catch (err) { /* keep as is */ }
  }
  core.onPageMessage(message).then(function (reply) {
    e.respond(reply);
  }, function (err) {
    e.respond({ error: String((err && err.message) || err) });
  });
});
