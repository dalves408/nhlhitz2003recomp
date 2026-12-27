# NHL Hitz 20-03 — Static Recompilation for Windows and Linux

A native port of the original Xbox **NHL Hitz 20-03 (USA)**. The game's x86 executable (`default.xbe`) is
statically recompiled to C. Windows uses D3D11, XAudio2 and SDL3 (controllers). Linux uses OpenGL and SDL3.

<a href="https://recomplauncher.com/game/nhlhitz2003recomp"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" alt="Get it on RecompLauncher" height="48"></picture></a>

## Download 1.0.4

Get the appropriate package from the [1.0.4 release](https://github.com/dalves408/nhlhitz2003recomp/releases/tag/v1.0.4).

| How you play | Download |
| --- | --- |
| Windows standalone | `NHLHitz2003-Setup-1.0.4.exe` |
| Linux | `NHLHitz2003-1.0.4-Linux-x64.AppImage` |
| RecompLauncher on Windows | `NHLHitz2003-1.0.4-Windows-x64.zip` |
| RecompLauncher on Linux | the same AppImage (the launcher picks it; the `.tar.gz` holds a copy) |

Version **1.0.4** (one version number for Windows and Linux):

- **More controllers.** Xbox, PlayStation (DualShock 4, DualSense), Nintendo Switch and most other pads work,
  can be plugged in while the game runs, and rumble. Every pad is read through SDL3 on both platforms
  (`SDL3.dll` is installed beside the game on Windows; the Linux AppImage includes it).
  Hold Back (Share) and press Start (Options) to open the settings menu, like F1.
- **Up to four controllers.** Each pad you connect gets its own port in the game; 1.0.3 only had port 1.
- **Logs.** Every launch writes `data\logs\play.log`; the nine before it are kept with their dates, and a crash adds
  a small `.dmp` file. When you report a problem, attach the newest files from that folder.
- **VSync on by default** for new installs: without it a fast camera pan judders. A setting you already chose
  is kept.
- **Portable.** Everything is in the install folder: saves, settings, the keymap, logs and caches are in its
  `data` folder. There is no uninstaller and no entry in Windows' Installed Apps; delete the folder to remove the game.
  The first time 1.0.4 starts, saves and settings an older version kept in `%LOCALAPPDATA%\NHLHitz2003` (Linux:
  `~/.local/share/nhlhitz2003`) are moved into `data`. When a file is in both places the newer copy wins and the
  older one goes to `data\old-appdata-backup` (Linux: `data/old-folder-backup`); nothing is deleted. If the
  install folder cannot be written (for example under Program Files), Windows falls back to the old folder.
- **Fixes:** the Esc and F1 overlays are recreated if the game window changed, so they can no longer stay
  invisible while the game is paused. On Linux the mouse pointer is hidden over the game.

Setup is unsigned: if Windows SmartScreen stops it, choose **More info**, then **Run anyway**.

Windows 1.0.3 fixes in-match controller rumble and the audio mix for skates,
hits, and puck sounds. Setup skips downloading the current texture pack when
it is already installed. Linux 1.0.3 is the first public Linux build. Make the
AppImage executable, then open it. Setup can reuse valid game files and existing
textures, and adds separate Play and Settings menu entries. Fresh settings
start fullscreen at 1× scale with the original 4:3 aspect ratio and a 60 FPS
cap. Existing settings are preserved.

Both RecompLauncher packages include a manifest for direct Play, settings, and
headless game-data import. See the [RecompLauncher integration guide](docs/RECOMPLAUNCHER.md)
and the [1.0.3 release notes](docs/RELEASE-1.0.3.md) for requirements and details.

Windows **1.0.2** adds an optional hi-res texture download in Setup, resumable
downloads with size/speed statistics, a Textures tab in Settings, F8 texture
toggling at 2x+ scale, and Windows idle display/sleep prevention. See the
[1.0.2 release notes](docs/RELEASE-1.0.2.md). The public installer contains no
debug kit or original game data and preserves settings and saves. The separate
[4x texture addon](https://github.com/dalves408/nhlhitz2003recomp/releases/tag/texture-pack-v1.0.1)
uses the same shared download as game Setup.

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

