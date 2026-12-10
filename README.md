# KitchenOwl for Pebble

Add items to your [KitchenOwl](https://kitchenowl.org) shopping list and tick them off from your Pebble watch.

![Pebble Time 2, Pebble Round 2 and Pebble 2 Duo](docs/screenshots/overview.png)

*Pebble Time 2, Round 2 and 2 Duo (emulator). The screenshots have item icons turned off; see [Item icons](#item-icons).*

## Features

- **Your list at a glance.** Items in shop order or alphabetically, with their amounts. The last list is kept on the watch, so it appears straight away.
- **Tick off with one click.** Select ticks an item off. It is removed in KitchenOwl about 2.5 seconds later, so a second click within that time undoes it.
- **Amounts like in KitchenOwl.** Hold Select on an item for KitchenOwl's amount chips: *1 · 2 · 3 · 200g · 500g · 500ml*, or *+1 · +2 · +5 · +10* when the item already has an amount.
- **Add by voice.** Hold Select on *Add item*, or choose *Voice*. "2 litres of milk and eggs" adds *Milk* (2 litres) and *Eggs*. English and German amount words and units are understood.
- **Add from suggestions and recent items.** These are KitchenOwl's own suggestions and the items you recently ticked off. Select adds an item; hold Select to add it with an amount.
- **Switch lists** on the watch, or in the settings on your phone.
- **Item icons** loaded from your own KitchenOwl server.
- **Touch** on Pebble Time 2 and Round 2. Tap to scroll and open things; tapping an item opens its menu (*Done* first, then amounts). Everything also works with buttons.
- Round layouts for Round 2 and Time Round. Black-and-white layouts for Pebble 2 and 2 Duo.

### Buttons

| Where | Select | Hold Select |
|---|---|---|
| *Add item* | Menu: Voice, Suggestions, Recent, Switch list, Refresh | Voice input |
| An item | Tick off / undo | Done + amounts |
| Suggestions / Recent | Add | Add with an amount |

## Setup

1. Install the app (see [Building](#building), or the Pebble appstore once published).
2. In the Pebble app on your phone, open the app's **settings**.
3. Enter your server address and your KitchenOwl username and password. If you sign in with SSO, use a long-lived token instead.
4. Choose the household and shopping list.

The password is only used once, to create a *long-lived token* named "Pebble watch". Only that token is stored on the phone. You can revoke it in KitchenOwl under *Settings → Sessions*, or with *Disconnect* in the app's settings.

The settings page is bundled in the app and talks to the phone part of the app directly. All requests to KitchenOwl go from your phone (PebbleKit JS). The watch itself never talks to the internet.

Requires a current Pebble mobile app (with bundled settings pages, 2.0 or later) and KitchenOwl with the `/api/auth/llt` endpoint (any recent release).

## Item icons

KitchenOwl's item icons are made by [Icons8](https://icons8.com) and may not be redistributed. So **none of them are part of this app or repository.** Instead:

- The phone loads the icon font from **your own** KitchenOwl server (found through the web app's `precache_manifest.json`).
- It loads the name-to-icon map (`item_icons.dart`) from KitchenOwl's GitHub repository, for the version your server reports in `version.json`. Icons are only turned on when the map matches the font exactly.
- The settings page draws the glyphs as small 1-bit images (24 px, or 28 px on Time 2 and Round 2) and keeps them on your phone.
- The watch receives only the icons of the items it shows.

If icons don't appear, the *Item icons* section of the settings page says why. Icons can be turned off there.

## How it works

```
┌───────────────┐  AppMessage   ┌──────────────────────┐   HTTPS    ┌────────────┐
│ Watch (C)     │ ────────────▶ │ Pebble app on phone  │ ─────────▶ │ KitchenOwl │
│ src/c/        │ ◀──────────── │ PebbleKit JS         │ ◀───────── │  server    │
└───────────────┘               │ src/pkjs/            │            └────────────┘
                                │ + settings page      │
                                │ src/config/          │
                                └──────────────────────┘
```

- **Watch** (`src/c/`), C for every platform (basalt, chalk, diorite, emery, flint, gabbro):
  - `list_window.c`: the list
  - `pick_window.c`: suggestions, recent items and lists
  - `menus.c`: action menus and dictation
  - `comm.c`: message queue and chunked transfers
  - `icons.c`: icon bitmaps
  - `cache.c`: offline copy of the list
  - `amounts.c`: KitchenOwl's amount chips
- **Phone** (`src/pkjs/`):
  - `core.js`: everything the watch and settings page ask for
  - `kitchenowl.js`: API client
  - `voice.js`: dictation parsing
  - `icons.js`: font and map loading
  - `protocol.js`: message encoding
- **Settings page**: `src/config/settings.html`, bundled into the pbw (`configPage`).

Messages between watch and phone are described in `src/c/app.h` and `src/pkjs/protocol.js`.

Why C on the watch? It is the most efficient option for CPU, memory and battery, and it runs on every Pebble model since the Pebble Time. JavaScript on the watch (Alloy) only runs on Time 2 and Round 2. To save battery the app also:
- sends items in batches
- sends each icon only once per session
- refreshes only when it opens and after changes
- turns the touch sensor on only while the list is visible

## Building

```sh
uv tool install pebble-tool      # Pebble SDK tool (Python 3.10–3.13)
pebble sdk install latest
pebble build                     # → build/pebble-kitchenowl.pbw
pebble install --phone <ip>      # or: pebble install --emulator emery
```

## Tests

```sh
node --test test/unit.test.js    # phone-side helpers
make -C test/c                   # amount chips and UTF-8 handling (host C compiler)
```

`test/integration.test.js` runs the whole phone side against a fresh KitchenOwl server. It covers:
- login and long-lived token
- voice adds with amounts
- amount chips and ticking off
- recent items, suggestions and switching lists
- icons, and revoking the token

`test/settings-page.mjs` drives the settings page in Chromium (Playwright) against a server. See the comments at the top of each file. To start a disposable server:

```sh
docker run -d --name ko-test -p 8080:8080 -e JWT_SECRET_KEY=$(openssl rand -hex 32) tombursch/kitchenowl:latest
KO_URL=http://localhost:8080 node --test test/integration.test.js
```

## License

MIT. See [LICENSE](LICENSE). KitchenOwl is a separate project by Tom Bursch and contributors; this app is not affiliated with it. KitchenOwl's item icons © Icons8 are not included (see above).
