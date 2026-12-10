"""Writes a phone-side store (storage.json from test/settings-page.mjs) into the emulator's
PebbleKit JS localStorage, so the watch app can be tested without the settings page.
  python3 test/seed-emulator.py storage.json <persist dir> <app uuid>"""
import dbm.dumb, json, os, sys

store, persist, uuid = sys.argv[1:4]
os.makedirs(os.path.join(persist, 'localstorage'), exist_ok=True)
db = dbm.dumb.open(os.path.join(persist, 'localstorage', uuid), 'c')
for key, value in json.load(open(store)).items():
    db[key] = value
db.close()
print('seeded', persist)
