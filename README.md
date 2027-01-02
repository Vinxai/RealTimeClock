# RTC, Real Time Clock, for PengVIn

Shows your computer's time at the top right of the map screen, in the look of the title's own clock at the top left. It runs on [VISE](https://github.com/letilav0/VISE).

![The top of the map screen: the title's clock on the left, RTC on the right](images/map.png)

Switch it on and open the map. There are no settings and no keys.

- It has the font, size and colour of the title's clock, because the title itself draws it.
- It follows the title's clock in showing `18:42` or `6:42 pm`, with the title's own word for am and pm in your language.
- It goes on while the map is open, although the title's time stands still there.

## What it needs

- PengVIn with mod interface 1.6 or newer, and its **VISE** mod
- title build 1.0.2.1. On any other build it switches itself off

0.1.0-pengvin.2 was tested in the title with VISE 1.2.6-pengvin.2, in 21:9, with the 24-hour and the 12-hour clock in English. 16:9 was tested with 0.1.0-pengvin.1 only. Other languages were not tried in the title.

## Install

1. Close the title.
2. Download `RTC-PengVIn-....zip` from the releases and unpack it.
3. Copy the `rtc` folder from it into PengVIn's mods folder, usually `~/.local/share/PengVIn/mods`.
4. Switch on **VISE** and **RTC** in PengVIn's **Mods** tab and start the title.

**Update:** the same again. **Remove:** delete the `rtc` folder.

## If something is wrong

`.pengvin/logs/vise.log` in the mods folder has lines starting with `[rtc]`:

- `plugin ... started`: it works. Once you open the map, another line says where the time was drawn.
- `not title build 1.0.2.1`: the title was updated, and the mod stays off until it is updated too.
- `a hook was refused` or `not as expected`: another mod may change the same part of the title. RTC stays off.

## For developers

`./build.sh` makes `compiled/rtc/` and the zip in `release/`; `./test.sh` also tries the library against a fake title. Both need g++ with C++20, and Python 3. How it works is at the top of `source/plugin/rtc.cpp`.

## Licence and credits

MIT: `LICENSE`. `source/plugin/vise.h` is VISE's and `source/pengvin/pengvin_mod.h` is PengVIn's, both MIT too: `licenses/`.
