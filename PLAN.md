# Plan

Each milestone has a GitHub issue. Status as of the first commit (2026-12-10).

## 1. Scaffold — done
Project created with the Pebble SDK 4.44 (`pebble new-project --c --javascript --ai`), plus README, LICENSE, CI and this plan.

## 2. API client and settings — done
- `src/pkjs/kitchenowl.js`: login → long-lived token → the temporary session is revoked; households, lists, items, suggestions, add, remove, description.
- Bundled settings page (`configPage`, live messages to PebbleKit JS):
  - connect with password or token
  - household and list pickers
  - watch options
  - disconnect, which revokes the token
- Tested against KitchenOwl 0.9.1 (`test/integration.test.js`, `test/settings-page.mjs`).

## 3. Protocol and main list — done
- Chunked AppMessage transfer and a send queue with retries (`comm.c`, `protocol.js`).
- MenuLayer list:
  - ticking off with a 2.5 s undo window
  - ticks pending at exit are sent at the next launch
  - offline copy in persistent storage
  - states: loading, not connected, no list, empty, error

## 4. Adding items and amounts — done
- ActionMenu: Voice, Suggestions, Recent, Switch list, Refresh.
- Dictation with confirmation. The phone splits "milk and eggs" and understands amounts, in English and German.
- KitchenOwl's amount chips on items (hold Select) and when adding from pickers.

## 5. Touch, round, icons — done, touch needs a hardware check
- `PBL_TOUCH`:
  - touch navigation for menus
  - tapping an item opens its menu, because touch has no long press
  - the touch sensor is only on while the list is visible
- Round layouts (chalk, gabbro). B/W (diorite, flint). Unobstructed area (Timeline Quick View).
- Item icons rendered from the user's own server font (Icons8 artwork is not redistributable).
- **Open:** the emulator can't inject touches, so tapping must be checked on a real Time 2 / Round 2.

## 6. Release — in progress
- CI: build the pbw and run the unit tests on every push.
- Open items:
  - test on real hardware: dictation, touch, a real phone app's settings page
  - appstore listing (screenshots, banner)
  - tag v0.1.0

## Ideas
- Live updates while the app is open (KitchenOwl has Socket.IO events).
- Categories as section headers.
- A timeline pin or a glance with the number of items left.
