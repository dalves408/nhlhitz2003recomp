# NHL Hitz 20-03 — Static Recompilation for Windows and Linux

[![Join the Discord](https://img.shields.io/badge/Discord-Join%20the%20community-5865F2?logo=discord&logoColor=white)](https://discord.gg/3PEbG27wYU)

A native port of the original Xbox **NHL Hitz 20-03 (USA)**. The game's x86 executable (`default.xbe`) is
statically recompiled to C. Windows uses D3D11, XAudio2 and SDL3 (controllers). Linux uses OpenGL and SDL3.

<a href="https://recomplauncher.com/game/nhlhitz2003recomp"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" alt="Get it on RecompLauncher" height="48"></picture></a>

Play on your own, with up to four controllers on one PC, or [online](#play-online) with Windows and Linux players together.

## Download

Get the files from the [releases page](https://github.com/dalves408/nhlhitz2003recomp/releases). The newest is
[**1.0.4**](https://github.com/dalves408/nhlhitz2003recomp/releases/tag/v1.0.4).

| How you play | Download |
| --- | --- |
| Windows standalone | `NHLHitz2003-Setup-1.0.4.exe` |
| Linux | `NHLHitz2003-1.0.4-Linux-x64.AppImage` |
| RecompLauncher on Windows | `NHLHitz2003-1.0.4-Windows-x64.zip` |
| RecompLauncher on Linux | the same AppImage (the launcher picks it; the `.tar.gz` holds a copy) |

- **Windows:** Setup is unsigned. If Windows SmartScreen stops it, choose **More info**, then **Run anyway**.
- **Linux:** make the AppImage executable, then open it. It needs x86-64, glibc 2.35 or newer (Ubuntu 22.04, Debian 12, Fedora
  36, SteamOS 3.5 and later) and an OpenGL 3.3 driver.
- **Updating:** choose the folder the game is already in. Game files, saves and settings are kept.
- **Hi-res textures** are optional: tick the box in Setup, or use the
  [separate texture add-on](https://github.com/dalves408/nhlhitz2003recomp/releases/tag/texture-pack-v1.0.1) for Windows.

## New in 1.0.4

- **Online play** for up to four players, with a lobby, chat and [chat from your phone](#chat-from-your-phone).
- **Up to four controllers.** Xbox, PlayStation (DualShock 4, DualSense), Nintendo Switch and most other pads work, each on its
  own port, and can be plugged in while the game runs. 1.0.3 only had port 1.
- **A new look** for Setup, Settings and the in-game menus.
- **SMAA Ultra** anti-aliasing, On or Off, replaces MSAA.
- **VSync on by default** for new installs: without it a fast camera pan judders. A setting you already chose is kept.
- **Portable.** Saves, settings, the keymap, logs and caches are in the install folder's `data` folder. There is no uninstaller;
  delete the folder to remove the game. The first start moves saves and settings there from where older versions kept them.
- **Logs.** Every launch writes `data\logs\play.log`; the nine before it are kept, and a crash on Windows adds a small `.dmp`
  file. When you report a problem, attach the newest files from that folder.

More in the [1.0.4 release notes](docs/RELEASE-1.0.4.md). Older versions: [1.0.3](docs/RELEASE-1.0.3.md),
[1.0.2](docs/RELEASE-1.0.2.md), [1.0.1](docs/RELEASE-1.0.1.md). For the launcher packages, see the
[RecompLauncher integration guide](docs/RECOMPLAUNCHER.md).

## Play online

Up to four players on up to four PCs, Windows and Linux in any mix; up to three can share one PC. Every PC runs the whole
game and only the controllers' input travels, so nothing is streamed.

1. Everyone installs the same version, then presses **F1** in the game and chooses the **ONLINE** tab.
2. Set your name and **Players on this PC**, with one controller for each.
3. One player sets **Play as** to **Host** and chooses **OPEN LOBBY**.
4. The others set **Play as** to **Join a friend**, use **FIND HOST** or type the host's address, and choose **JOIN LOBBY**.
5. When everyone is there, the host chooses **START GAME**. Every game restarts into the online game.

The host is player 1 and their saves are used; the guests' own saves are not touched. F1 does not pause an online game.
**LEAVE ONLINE** on the same tab goes back to playing offline.

**Windows Firewall:** hosting and phone chat need it open; joining does not. Any one of these does it:
- tick **Open Windows Firewall ports** in Setup;
- choose **OPEN FIREWALL PORTS** on the ONLINE page of the Settings program (the same button closes them again);
- choose **OPEN FIREWALL** on the ONLINE tab of the F1 menu;
- choose **Allow** when Windows asks.

**Over the internet:** the host's router must forward **UDP port 27620** to their PC (the port can be changed on the ONLINE tab),
or everyone joins the same VPN, such as [Tailscale](https://tailscale.com). Play on a home network and a short match over
Tailscale are tested; a forwarded port is not yet, so please report how it goes.

**If it is slow or stops:** the slowest PC sets the pace for everyone. When a connection drops, a screen shows the wait and
lets you keep waiting, play on or leave.

### Chat from your phone

In the lobby or an online game choose **PHONE CHAT**, or press **Y** on a controller, and scan the QR code with your phone's
camera. The chat opens in the phone's browser. The phone must be on the same network as the PC.

**No game data is included.** You need your own legally owned copy of the game (Title ID `0x4D57000B`). The ISO, its
extracted files, the XBE and the C generated from it are never committed.

## Windows build requirements

- Windows 10/11 x64, a D3D11 GPU
- Visual Studio 2022 (or Build Tools) with the C++ workload and its "C++ Clang Compiler for Windows" component
- CMake 3.20+
- Python 3.12 with `capstone` 5.0.7 (`pip install capstone==5.0.7`)

## Build on Windows

For the Linux build and packaging, see [docs/LINUX.md](docs/LINUX.md) and the
[Linux packaging notes](native/installer/linux/README.md).

### 1. Clone with the toolkit submodule

```powershell
git clone --recurse-submodules https://github.com/dalves408/nhlhitz2003recomp.git
cd nhlhitz2003recomp
```

The recompiler and runtime are [sp00nznet/xboxrecomp](https://github.com/sp00nznet/xboxrecomp), pinned in
`tools/xboxrecomp`.

### 2. Provide the game files

```powershell
extract-xiso -x "NHL Hitz 2003 (USA).iso" -d extracted
mkdir game_files; copy extracted\default.xbe game_files\
cmd /c mklink /J native\game extracted
```

### 3. Recompile the XBE to C

```powershell
python scripts/prepare.py
```

This writes the generated C into `native/src/recomp/gen/`. It takes about 15 minutes. Use
`--from-stage disasm|identify|abi|recompile` to resume a later stage.

### 4. Build and run

```powershell
cmake -S native -B native/build -G "Visual Studio 17 2022" -A x64
cmake --build native/build --config Release --target nhl_hitz_2003_recomp --parallel 6
cd native
.\build\Release\nhl_hitz_2003.exe
```

Or double-click `play.bat`, which builds and launches. `play-debug.bat` builds the debug flavor
(`-DHITZ_DEBUGKIT=ON`), which writes crash, hang and mark dumps to `data\debug`
beside the program.

Windows builds use `nhl_hitz_2003.exe` for normal play and `nhl_hitz_2003-db.exe`
for the debug kit. Debug banners show the configured version and stay inside
the game window. Updated installers remove the legacy
`nhl_hitz_2003_recomp.exe` during repair/update and preserve the other new EXE
when it is already installed. See [debug installer behavior](docs/DEBUG_INSTALLER_NAMING.md).

Settings and saves are stored in the install folder's `data` folder (`%LOCALAPPDATA%\NHLHitz2003` before 1.0.4,
and still the fallback when the install folder cannot be written). Press **F1** in game for the settings overlay,
or hold Back and press Start on controller 1.
Press **F8** to toggle an installed hi-res texture pack at Render Scale **2x or higher**.
At native 1x scale F8 is ignored. The toggle saves the same setting as the F1 menu.
While running, the Windows game prevents idle display-off and automatic sleep,
including during controller-only play. Normal power behavior resumes on exit.

## Controls

Controllers work without setup: Xbox, PlayStation, Switch and most other pads, all through SDL3. They can be
plugged in or removed while the game runs, and rumble. Keyboard:

| Key | Xbox |
|---|---|
| Enter / Backspace | Start / Back |
| Z / X / C / V | A / B / X / Y |
| Arrows | D-pad |
| W A S D / I J K L | Left / right stick |
| Q / E | White / Black |
| 1 / 3 | Left / right trigger |

## Credits and licenses

- [xboxrecomp](https://github.com/sp00nznet/xboxrecomp) by sp00nznet (MIT; the APU and NV2A components derive from
  [xemu](https://github.com/xemu-project/xemu), LGPL-2.1+). Files in `native/overrides/` are modified copies of
  toolkit files and keep their licenses.
- [CORE-Math](https://gitlab.inria.fr/core-math/core-math) (MIT): correctly rounded math, so every PC in an online game agrees.
- [SMAA](https://github.com/iryoku/smaa) (MIT) and [SDL3](https://www.libsdl.org) (zlib).
- NHL Hitz 2003 is © Midway. This project is not affiliated with or endorsed by Midway, the NHL or Microsoft, and it
  distributes no game code or assets.

Windows replacement-pack DDS support, caching, asynchronous loading, controls
and measured limitations are documented in
[Windows texture performance](docs/WINDOWS_TEXTURE_PERFORMANCE.md).

The graphics-pool exhaustion fix and timestamped runtime video-setting logs
are described in [Windows memory recovery](docs/WINDOWS_MEMORY_RECOVERY.md).

The optional DDS pack is available through the
[standalone texture add-on installer](docs/STANDALONE_TEXTURE_INSTALLER.md).
It detects the installed game folder and extracts without an uninstaller or
Windows application registration. The included config.exe has a Textures tab
for the master switch and texture categories. The 1.0.2 game installer
has an optional texture-pack checkbox. Both installers prefer a verified
texture.bin beside Setup and otherwise share a resumable download cache.
After success, Setup asks whether to keep its downloaded BIN for repairs/reinstalls;
the default is to delete it on exit. User-supplied sibling BINs are preserved.
The [shared payload and installer notes](docs/SHARED_TEXTURE_PAYLOAD.md) include
the published BIN URL, checksum, build commands and validation results.
The [texture detection notes](docs/INSTALLER_FUTURE_FIXES.md) describe how
Windows 1.0.3 Setup recognizes and keeps the current pack.

## Linux (optional)

A native Linux OpenGL player lives alongside the Windows build. See [docs/LINUX.md](docs/LINUX.md) for dependencies, build, and `linux/play.sh`. Since 1.0.4 it is built on SDL3 by default (`-DHITZ_SDL3=OFF` builds the older SDL2 player), and it is portable: saves, settings and logs are in the install folder's `data` folder.

