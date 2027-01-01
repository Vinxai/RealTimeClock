# RTC, Real Time Clock

Shows your computer's time at the top right of the map screen, in the look of the title's own clock at the top left. It runs on [VISE](https://github.com/letilav0/VISE).

![The top of the map screen: the title's clock on the left, RTC on the right](images/map.png)

- Same font, size and colour: the title draws it itself.
- Follows the title's clock in showing `18:42` or `6:42 pm`.
- Goes on while the map is open.
- No settings, no keys.

Version 0.1.0, for title build 1.0.2.1 and VISE 0.9.8 or newer. On any other title build it switches itself off.

**Not yet tested in the title on Windows.** The same code was tested in the title on Linux. This build was only tried outside the title, with VISE's own code for hooks. If something is wrong, please open an [issue](https://github.com/Vinxai/RealTimeClock/issues).

## Install

1. Close the title.
2. Download the newest `RTC-....zip` from [Releases](https://github.com/Vinxai/RealTimeClock/releases) and unpack it.
3. Copy the `plugins` folder from it into the title's folder, the one where VISE is installed. It already has a folder with this name: let Windows merge them.
4. Start the title and open the map.

**Remove:** close the title and delete `plugins\rtc.asi`. It leaves nothing else behind.

**No clock?** Lines starting with `[rtc]` in `vise.log` say why.

## Build

On Windows, with Visual Studio or its Build Tools (C++): `powershell -ExecutionPolicy Bypass -File build.ps1`

MIT licence: `LICENSE`. VISE's licence, for `source/plugin/vise.h`: `licenses/VISE.txt`.
