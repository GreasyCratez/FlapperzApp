# Flapperz, the app

![Flapperz](docs/screenshots/flapperz-app.png)

Flapperz for standalone MPCs as an **app** (an Akai "Launcher"): it has its own picture in the MPC's menu and is not in the instrument list.
Any pad, any key, any button or a touch flaps. Three skies, medals at 5, 15, 30 and 50 points, five best scores.

Opening it closes the MPC software, and unsaved work is lost: that is how Akai's app format works. "Back to the MPC" starts it again, and so does a crash.
Needs MPC OS 3.11 or later with Launchers on. Not for the MPC Sample.

**State (1.0.3, 2026-12-31):** tested on the MPC Key 61 (MPC OS 3.11.0.12). 1.0.3 turns the picture the right way up on the MPC X, X SE and XL;
that part was tested on a pretend MPC only. Not tried on a 64-bit MPC.

The Flapperz instrument is a separate plugin ([GreasyCratez/Flapperz](https://github.com/GreasyCratez/Flapperz)). Its scores live in MPC projects and do not come along.

## Install

1. Download `Flapperz-1.0.3-MPC.zip` from the release and unzip it.
2. Copy the folder `Launchers` to the top of a USB stick or SD card, and put that in the MPC. (Is there a `Launchers` folder
   already? Put `Flapperz` in it.)
3. On the MPC: Preferences > Enhancements > Enable Enhancements. Launchers must be on.
4. **Save your project first**: opening the app closes the MPC software.
5. Open the menu, go to the last page, touch "Flapperz (save first)". To stop: **Back to the MPC** in the main menu.

## Build and test
    sh tools/art/render.sh        # all pictures (Blender 5.1), about 5 minutes; --fast for a draft in one minute
    python tools/pack.py          # assets/art.bin from build/art
    python tools/sounds.py        # assets/sound.bin, the sounds of the instrument
    python tools/build.py         # build/Launchers/Flapperz and dist/Flapperz-<version>-MPC.zip
    python tools/build_web.py     # build/web/Flapperz.html, the same game in a browser
    tests/shots.cpp               # rules, every course can be flown, a picture of every page in build/shots
    python3 tests/run.py          # Linux or WSL: a pretend Key 61, address and thread checkers, crashes

`src/game.h` rules. `src/app.h` pages and drawing. `src/panel.h`, `sound.h`, `main.cpp` the MPC (from Stackz). `src/web.cpp` the browser.

The app folder is expected at `<sdk>/plugins/Flapperz/app` of the MPC plugin SDK; elsewhere, set `MPC_SDK`. `tools/sounds.py` carries the sounds of the
instrument over; the engine it mentions (`../../src`) is in the instrument's repository, and the script runs without it.

## Changes

- 1.0.3: the picture turns itself the right way up on the MPC X, X SE and XL. Tested on a pretend one only.
- 1.0.2: much quieter at every Sound level.
- 1.0.1: green pipes under every sky, with a dark inner edge.
- 1.0.0: first version as an app.

## Contact

Found a bug? Open an issue here with the app version, your MPC model and MPC OS version.
Anything else: [support@greasy.wtf](mailto:support@greasy.wtf). New releases and announcements:
[Discord](https://greasy.wtf/discord). Made something with it? We love being tagged:
[X @GreasyCratez](https://x.com/GreasyCratez) · [Instagram @greasy.wtf](https://instagram.com/greasy.wtf) ·
[Reddit u/GreasyCratez](https://www.reddit.com/user/GreasyCratez/),
or post it in #show-and-tell on [Discord](https://greasy.wtf/discord).
All GreasyCratez plugins: [greasy.wtf/cratez](https://greasy.wtf/cratez) and [mpcplug.com](https://mpcplug.com).
The plugins are free. [Leave a tip](https://ko-fi.com/greazy).

## Licence

MIT, (c) 2026 GreasyCratez. Art and sounds are our own. `stb_image.h` is public domain. Fonts: Archivo Black, Barlow (OFL). Independent project, not affiliated with inMusic or Akai.
