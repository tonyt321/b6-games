# Make a game or app for the B6

A B6 app is one small C program. The player calls it when a button is pressed,
the wheel turns or its timer ends, and the app draws a list or a picture. This
folder has everything to write one, try it on a PC, build it and publish it.

* [Set up](#set-up)
* [Your first app in five minutes](#your-first-app-in-five-minutes)
* [How an app runs](#how-an-app-runs)
* [Buttons and wheel](#buttons-and-wheel)
* [Draw](#draw)
* [Time and animation](#time-and-animation)
* [Memory](#memory)
* [Large games: stream assets from the card](#large-games-stream-assets-from-the-card)
* [Save](#save)
* [Sound, music and volume](#sound-music-and-volume)
* [C without a standard library](#c-without-a-standard-library)
* [Test on the PC](#test-on-the-pc)
* [Install on a player](#install-on-a-player)
* [Publish in the App Store](#publish-in-the-app-store)
* [Limits](#limits)
* [When something does not work](#when-something-does-not-work)
* [File formats](#file-formats)

No B6 board has run any of this yet. Everything here was tested on the PC and in
the firmware's simulator. Speeds on the real player can differ.

| File | What it is |
| --- | --- |
| [b6_app.h](b6_app.h) | The whole interface between an app and the player |
| [kit.py](kit.py) | Builds apps and makes App Store files |
| [play.py](play.py) | Runs an app on the PC, in a window or from a script |
| [examples](examples) | Five small apps to copy from |

## Set up

1. **Python 3.8 or later.**
2. **A C compiler for the PC**, for the preview. If you have no `gcc` or `clang`,
   this one works on every system:

   ```sh
   python -m pip install ziglang
   ```

   Its first run takes a minute or two.
3. **A RISC-V compiler**, to build for the player. You can start without it and
   use only the preview.
   * **Ubuntu, Debian or WSL:** `sudo apt install gcc-riscv64-unknown-elf` (about 30 MB to download).
   * **Windows, macOS and other Linux:** take `riscv32-esp-elf` for your system from
     [Espressif's releases](https://github.com/espressif/crosstool-NG/releases/tag/esp-15.2.0_20251204)
     (several hundred MB). Unpack it and put its `bin` folder on `PATH`, or set
     `B6_GCC` to the full path of `riscv32-esp-elf-gcc`. If you have ESP-IDF, the
     kit finds its compiler by itself.

The kit was tested on Windows with Espressif's GCC 15.2 and on Ubuntu 20.04 with
its GCC 9.3. macOS should work but has not been tried.

## Your first app in five minutes

Copy this repository, then make a folder for your app with one file, `main.c`:

```c
#include "b6_app.h"

int b6_event(const b6_event_t *e)
{
    static int row;
    if (e->key == B6_LEAVE) return B6_CLOSE;
    row += e->delta;
    if (row < 0) row = 0;
    if (row > 2) row = 2;
    static const char *const items[] = { "Tea", "Coffee", "Water" };
    e->list(items, 3, row);
    return 0;
}
```

Try it, then build it:

```sh
python sdk/play.py my-app/main.c
python sdk/kit.py dev my-app/main.c --name "My App" --id dev.yourname-my-app
```

The second line writes `dist/dev.yourname-my-app.b6dev`, ready to
[install](#install-on-a-player). Add `--game` to both lines for a game.

Good places to continue:

| Example | Shows |
| --- | --- |
| [hello](examples/hello/main.c) | List, wheel, button, a saved number |
| [stopwatch](examples/stopwatch/main.c) | Timer, changing text |
| [music-remote](examples/music-remote/main.c) | Pause, volume, opening another page |
| [rally](examples/rally/main.c) | A complete paddle game that redraws only what changed |
| [scroll-world](examples/scroll-world/main.c) | A 4 MB landscape streamed from the card |

The [36 games](../README.md) in this repository are larger examples. They were
written as separate engines, and [common/b6game.h](../common/b6game.h) connects
each one to the player: held buttons, partial redraws, full screen, sound cues
and saves. Use it if you port an engine that draws 320 × 240 pixels with a palette.

## How an app runs

You write one function, `int b6_event(const b6_event_t *e)`. The player calls it
once at the start (`key` and `delta` are zero), then for every input and every
timer. What you return decides what happens next:

| Return | Meaning |
| --- | --- |
| `0` | Sleep until the next input |
| a positive number | Call again after that many milliseconds, or sooner for an input |
| `B6_CLOSE` | Close the app |
| `B6_SHOW_PLAYER` | Close it and show Now Playing |
| `e->open("dev.other-app")` | Close it and open another app |

* **Menu always leaves.** The app gets `B6_LEAVE` as its very last event. It also
  comes after you return `B6_CLOSE` yourself, so it is the one place to save.
* `e` is only valid during the call. Copy what you need. Never keep the pointer.
* Return quickly. Never wait in a loop for a button or for time to pass: nothing
  else can reach the app meanwhile, not even Menu.
* Static variables keep their values between events and start fresh each time the
  app opens.
* There is one task and one function. No threads, files, network or audio stream.

## Buttons and wheel

`e->key` is a button that was pressed. `e->delta` is how far the wheel turned,
positive is clockwise. `e->held` has all buttons that are down right now.

| Button | `key` | Comes |
| --- | --- | --- |
| Next, Previous, Play | `B6_NEXT`, `B6_PREVIOUS`, `B6_PLAY` | when pressed |
| Center | `B6_CENTER` | when released |
| Center held for 650 ms | `B6_HOLD_CENTER` | while still down, and then no `B6_CENTER` |
| Menu | `B6_LEAVE` | always the last event |

* For "hold to charge, let go to jump", use `e->held` and compare it with its last
  value. Every change brings an event. Center shows in `held` at once. A button that
  opened the app counts only after it was released.
* The wheel has 96 positions a turn. The player adds them up and reports one step for
  every 6, which is good for lists: 16 steps a turn. For finer steering, call
  `e->service(B6_WHEEL_UNIT, n)` once at the start with 1 (96 steps) to 12 (8 steps).
* A fast turn can bring a `delta` of more than 1. Always use the number, not just its sign.
* There is no touch position, no touch screen and no keyboard. Every action needs
  the wheel or one of the four buttons.

## Draw

**Lists.** `e->list(items, count, selected)` shows the player's normal menu with
your texts. It scrolls by itself. The texts must stay valid, so use static
variables. `count` is at least 1 and `selected` below it.

**Pictures.** `e->draw(x, y, w, h, pixels, last)` copies a rectangle to the screen.

* The area is 320 × 220 below the title bar. A `--game` can use the whole 320 × 240:
  call `e->service(B6_FULL_SCREEN, 1)` before the first `draw`. It returns 1 if you
  have it. Otherwise stay within 220 rows.
* Pixels are RGB565 in a `uint16_t`: `(r >> 3) << 11 | (g >> 2) << 5 | b >> 3`.
* One call takes **at most 1,920 pixels**, for example 320 × 6 or 40 × 48. Draw a
  larger picture as several tiles.
* Pass `last = 1` with the final tile of each frame, 0 with the others.
* The pixels are copied, so one small static buffer is enough for the whole frame.
* A rectangle outside the screen or over the limit closes the app.

```c
static uint16_t strip[320 * 6];
for (int y = 0; y < 220; y += 6) {
    int rows = 220 - y < 6 ? 220 - y : 6;
    for (int r = 0; r < rows; r++)
        for (int x = 0; x < 320; x++) strip[r * 320 + x] = color_at(x, y + r);
    e->draw(0, y, 320, rows, strip, y + rows == 220);
}
```

**Draw only what changed.** This matters more than anything else for speed. A full
screen is 153,600 bytes through a serial cable. In the simulator, redrawing about 66
rows a frame keeps 30 frames a second, and full screens can fall to about 11.
Redraw the old and new place of what moved, as [rally](examples/rally/main.c) does.

There is no text for pictures. Bring your own small font, or show text with `list`.

## Time and animation

`e->ms` counts milliseconds. It wraps around, so compare times by subtracting:
`(int32_t)(e->ms - due) >= 0`. Input events come between your timer events, so
move the game by the clock and not once per event:

```c
static uint32_t due;
...
if (!started) due = e->ms;
if ((int32_t)(e->ms - due) >= 0) {
    update_and_draw(e);
    e->service(B6_GAME_FRAME, 30);
    due += 33;                                       // 30 frames a second
    if ((int32_t)(e->ms - due) >= 0) due = e->ms + 1; // too slow: do not try to catch up
}
return (int32_t)(due - e->ms);
```

`e->service(B6_GAME_FRAME, 30)` (or 60, but keep to one) after each finished frame
lets the player measure a `--game`. Call it with 0 when the game pauses. A paused
game should return 0 and sleep, which saves battery.

## Memory

| Where | Size | For |
| --- | --- | --- |
| Code slot | 32,512 bytes for code, constants **and** static variables | Logic and small, busy tables. The fastest memory |
| `e->memory` | 256 KiB, up to 4 MiB with `--memory 1024` (in KiB) | Frame buffers, maps, sounds, everything big. Starts zeroed |
| `e->data` | up to 4 MiB with `--data art.bin` | Fixed art, levels and tables. Read only, loaded before the start |
| `e->fetch` | up to 32 MiB with `--assets world.bin` | What a game needs only now and then. Stays on the card |

* `e->memory` can be NULL and `e->memory_size` 0 when the player has nothing to
  spare. Check it at the first event and show a message instead of crashing.
* `e->memory`, `e->data` and their contents stay in place until the app closes.
* The stack is small. Keep arrays of more than about 100 bytes static or in `e->memory`.
* Ask only for the memory you need. The kit prints how much of the slot is used.
* `e->data` starts at a multiple of 64. Write the file with little-endian numbers.

## Large games: stream assets from the card

Put all levels, pictures and animations in one file and add it with `--assets`.
Load the parts you need into your own memory while the game runs.

```sh
python sdk/kit.py dev my-game/main.c --name "My Game" --id dev.yourname-my-game --game --assets my-game/world.bin --memory 1024
```

```c
static int ready;                                       // static or in e->memory, never on the stack
...
int asked = e->fetch(offset, buffer, size, &ready);     // returns at once
...
if (b6_fetched(&ready) == 1) { /* the bytes are in buffer */ }
```

* `fetch` returns 1 when the request is accepted, 0 when 16 requests are already waiting
  (ask again on a later frame) and -1 when it is wrong: outside the file, or a buffer
  that is not in `e->memory` or a static variable.
* The state is 0 while the bytes are on their way, then 1. It is -1 if the card was
  pulled or that part of the file is damaged. Draw something simple there and go on.
* Leave the buffer and the state alone until the state changes. No event tells you, so
  look again on the next frame. Requests are answered in order.
* **Ask early.** Music gets the card first. Load what is just outside the screen before
  it scrolls in, and the next level while this one is still played.
* The file is read in blocks of 4 KiB. A small piece costs a whole block, so keep things
  that appear together next to each other. Start larger pieces at multiples of 4,096.
* The player does not know what is in the file. Put a table of offsets in your code or in `--data`.
* Leaving drops all waiting requests. You do not have to wait for them.

[scroll-world](examples/scroll-world/main.c) is a complete example in 90 lines. In the
simulator a test read 200 KB a second at a steady 30 frames while a song played without a
gap. Nobody has measured a real card in the player yet, so plan for less.

## Save

```c
e->save("best", &best, sizeof best);
if (e->load("best", &best, sizeof best) != sizeof best) best = 0;
```

* Each app has its own private records. A key has 1 to 40 lowercase letters, digits,
  `_` or `-`. A record holds up to 65,536 bytes.
* `load` returns the size, or a negative number if there is no record or it does not fit.
  `load(key, NULL, 0)` only asks for the size. `save(key, NULL, 0)` deletes the record.
* Save when something changed and at `B6_LEAVE`, not on every frame. A save writes to the card.
* Check what you load. A record can come from an older version of your app or a damaged
  card. Put a version number first and reject values that make no sense.
* The saves belong to the ID. Keep it when you update.

## Sound, music and volume

* **Tones.** `e->service(B6_PLAY_TONE, B6_NOTE(880, 40))` starts a beep of 880 Hz for
  40 ms and returns at once. 100 to 8,000 Hz, up to 2,000 ms, one at a time, 0 stops it. For
  a tune, start the next note from your timer. It returns 0 when the volume is zero or
  the buzzer is not available, so never depend on sound. The buzzer of the real board is still
  switched off.
* **Music.** Apps share the player with the current song. A `--game` stops it at the start, unless
  the owner turned on **Settings → Music in Games**. `--exclusive` marks a demanding game
  that always stops it and lets the second processor core send its tiles.

| Call | Result |
| --- | --- |
| `service(B6_IS_PLAYING, 0)` | 1 while a song is open, also when paused |
| `service(B6_IS_PAUSED, 0)` | 1 when paused |
| `service(B6_SET_PAUSE, 1)` | Pause, or continue with 0 |
| `service(B6_ELAPSED, 0)` | Position in the song in milliseconds |
| `service(B6_VOLUME, 0)` | 0 to 100 |
| `service(B6_SET_VOLUME, n)` | Set it. Do that only when the user asks for it |

An app cannot play its own recorded audio.

## C without a standard library

An app is freestanding C. There is no `printf`, `malloc`, `rand` or `sin`.

* **Included when you use them:** `memcpy`, `memmove`, `memset`, `memcmp`, `strlen`,
  64-bit division, `float` and `double`. Call `__builtin_memcpy` and so on, or declare them yourself.
  `<string.h>` is not part of every compiler, `<stdint.h>` and `<stddef.h>` are.
* **Fractions are slow.** The processor has no floating point unit. Use whole numbers
  with a fixed scale for anything that runs per pixel or per object, such as `x` in 1/256 pixels.
* **Random numbers:** `seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;` with
  `static uint32_t seed`, started from `e->ms | 1` at the first button.
* **Sine:** a small table of whole numbers.
* **Text:** write digits into a static text, as [hello](examples/hello/main.c) does.
* Warnings are errors. `b6_event` is in one C file, which can `#include` others.
* If the code gets too big, move tables to `--data` and arrays to `e->memory` first.

## Test on the PC

`play.py` takes the same options as `kit.py dev`:

```sh
python sdk/play.py my-game/main.c --game --assets my-game/world.bin --memory 1024
```

| Key | Button |
| --- | --- |
| Arrow keys, mouse wheel | Wheel |
| Enter or Space | Center |
| D / A | Next / Previous |
| P | Play |
| Esc | Menu |

It stops an app that breaks a rule, such as drawing outside the screen or writing past
its memory, and says what was wrong. With `--keys` it plays a script without a window,
much faster than real time:

```sh
python sdk/play.py my-game/main.c --game --keys "wait:500 shot:title select 5 -3 rand:60000 shot:end"
```

`rand:60000` presses random buttons for a minute of game time. `shot:NAME` writes a
picture. The command fails when a rule was broken, so it also works in automated tests. Try
these too:

* `--no-memory`: the player has no memory to spare
* `--no-full`: full screen is refused
* `--card 50`: a slow card for `--assets`, in KB per second

The preview cannot tell you if a game is **fast** enough: a PC is far quicker than the
player. It has no music and draws lists in a plain style. The firmware's own simulator is not
public.

## Install on a player

1. Turn on **Settings → Developer Apps**.
2. Copy the `.b6dev` file to the `/Apps` folder of the card. Keep the file name.
3. Open **Apps**, or **Apps → Games** for a `--game`.

To update, leave the app and replace the file. **Settings → Manage Apps** removes it. If the
player says **This app is damaged**, copy the file again.

## Publish in the App Store

Anyone can publish. A *source* is a public GitHub repository or a web folder, and people
type its address on the player. No account with us, no signature, no approval.

**Apps are not checked by anyone and have full control of the player and its card. Say so to
your users, and only add sources of people you trust.**

1. Build all your apps into one folder, each with its own ID.

   ```sh
   python sdk/kit.py dev my-game/main.c --name "My Game" --id dev.yourname-my-game --version 1 --game --output dist
   ```

2. Make the store files. The first folder must be new.

   ```sh
   python sdk/kit.py source release-1 dist
   ```

3. On GitHub, open your public repository, choose **Releases → Draft a new release**, enter a
   new tag such as `v1` and attach **every** file from `release-1`. Do not rename them. Wait
   for all uploads, leave **Set as a pre-release** off, keep **Set as the latest release** on
   and publish. Or in one line: `gh release create v1 release-1/*`.
4. On the player: **Apps → App Store → Sources → Add Source**, then type `owner/repo`.

A web folder works too: put the same files on any HTTPS site without subfolders. For
`https://example.org/my-apps/apps.bin`, people type `example.org/my-apps`. When you update it,
upload `apps.bin` last.

**Updates.** Keep the ID, raise `--version`, build, make a new folder with **all** your apps
and publish it as the latest release. The player only reads the latest release, so an app that
is missing there disappears from the store. A changed app with the same version is not offered
as an update.

**IDs.** Two apps with the same ID share one save folder, and an app from another source
cannot replace the installed one. Put your name in the ID: `dev.yourname-game`.

**Moving** to another repository or site counts as a different source. People then have to
remove the app and install it again.

## Limits

| What | Limit |
| --- | --- |
| Code, constants and static variables | 32,512 bytes |
| `--memory` | 256 to 4,096 KiB |
| `--data` | 4 MiB |
| `--assets` | 32 MiB |
| Waiting `fetch` requests | 16 |
| One `draw` | 1,920 pixels |
| One saved record | 65,536 bytes |
| ID | `dev.` and lowercase letters, digits, `.`, `-`. 31 characters in all |
| Name | 31 plain ASCII characters |
| Version | 1 to 255 |
| Apps in one source | 256 |
| Sources on a player | 8, with 512 apps together |

Apps with `--assets`, or with more than 256 KiB of `--memory`, need firmware from 2026-12-23
or later. Older firmware does not list them and may refuse a whole source that has one.

## When something does not work

| Problem | Reason |
| --- | --- |
| ``region `slot' overflowed by … bytes`` | Too much code or static data. Move tables to `--data`, arrays to `e->memory` |
| ``undefined reference to `sin'`` or `printf` | Not available, see [C without a standard library](#c-without-a-standard-library) |
| `Provide a b6_event entry point` | The function is missing, static or misspelled |
| The app closes at once | A `draw` or `list` outside the rules. `play.py` names it |
| Nothing moves | You returned 0. Return the milliseconds to the next frame |
| The game speeds up when the wheel turns | It moves once per event. Use the clock, see [Time and animation](#time-and-animation) |
| Works on the PC, wrong on the player | Often a variable without a start value, or code that expects 64-bit pointers. On the player `int`, `long` and pointers have 32 bits |
| The player does not list the app | **Developer Apps** is off, the file is not in `/Apps`, or it is too new for the firmware |
| The store does not offer the update | The version was not raised, or the release is not the latest one |

## File formats

You only need this to write your own tools. All numbers are little-endian.

**`.b6dev`**

| Bytes | Content |
| --- | --- |
| 6 | `B6DEV` and the format: 2, or 3 with assets or more than 256 KiB of memory |
| 1, 1 | 0 app, 1 game, 3 exclusive game; version |
| 4 | Size of the code |
| 32, 32 | ID and name, filled with zeros |
| 4 | Size of the data |
| 4, 4 | Format 3 only: size of the assets, bytes of work memory (a multiple of 64) |
| … | Code, linked to run at `0x2e000000` with `b6_event` first. RV32IMAC, ILP32 |
| … | Data |
| 4 each | Format 3 only: CRC32 of every 4,096 bytes of the assets |
| 4 | CRC32 of everything before it |
| … | With assets: zeros up to a multiple of 512, then the assets |

**`apps.bin`** has 108 bytes for each app: ID (32), name (32), game byte, version, two
zeros, file size (4) and SHA-256 of the file (32). The file itself is stored beside it as
the SHA-256 in lowercase hexadecimal with `.bin` at the end.

## License

The kit and the examples are under the [MIT License](../LICENSE). Copy from them as you like,
also for apps that you sell. The license of your own app is up to you.

## Work on the kit

`python sdk/test_sdk.py` tests the kit, the preview and the examples in about 15 seconds.
