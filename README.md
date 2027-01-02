<p align="center">
  <img src="docs/images/header.png" alt="NHL Hitz 20-03, native PC recompilation for Windows and Linux" width="100%">
</p>

<p align="center">
  <a href="https://github.com/dalves408/nhlhitz2003recomp/releases/latest"><img src="https://img.shields.io/github/v/release/dalves408/nhlhitz2003recomp?label=release&color=e8590c" alt="Latest release"></a>
  <a href="https://github.com/dalves408/nhlhitz2003recomp/releases"><img src="https://img.shields.io/github/downloads/dalves408/nhlhitz2003recomp/total?color=e8590c" alt="Downloads"></a>
  <img src="https://img.shields.io/badge/Windows-10%20%7C%2011-0b3a7e" alt="Windows 10 and 11">
  <img src="https://img.shields.io/badge/Linux-x86--64%20AppImage-0b3a7e" alt="Linux AppImage">
  <img src="https://img.shields.io/badge/Android-10%20and%20later-0b3a7e" alt="Android 10 and later">
  <a href="https://discord.gg/3PEbG27wYU"><img src="https://img.shields.io/badge/Discord-Join%20the%20community-5865F2?logo=discord&logoColor=white" alt="Join the Discord"></a>
</p>

<p align="center">
  <a href="https://recomplauncher.com/game/nhlhitz2003recomp"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" alt="Get it on RecompLauncher" height="48"></picture></a>
</p>

# NHL Hitz 20-03 for PC

**NHL Hitz 20-03** (original Xbox, USA) running natively on Windows and Linux. The game's own code is statically recompiled to C, with
sharper graphics, support for most controllers, and up to four players on one PC or [online](#play-online).

> [!IMPORTANT]
> **No game data is included.** You need your own legally owned copy of NHL Hitz 20-03 for Xbox (USA).

<p align="center">
  <b><a href="#download">Download</a></b> &nbsp;|&nbsp; <a href="#features">Features</a> &nbsp;|&nbsp; <a href="#install">Install</a> &nbsp;|&nbsp; <a href="#play-online">Play online</a> &nbsp;|&nbsp; <a href="#settings">Settings</a> &nbsp;|&nbsp; <a href="#controls">Controls</a> &nbsp;|&nbsp; <a href="#build-from-source">Build</a>
</p>

## Screenshots

<table>
  <tr>
    <td><img src="docs/images/screenshots/faceoff.jpg" alt="A faceoff at centre ice"></td>
    <td><img src="docs/images/screenshots/shot.jpg" alt="A shot on goal, with the shot speed shown"></td>
  </tr>
  <tr>
    <td><img src="docs/images/screenshots/goalie.jpg" alt="The goalie after a penalty call"></td>
    <td><img src="docs/images/screenshots/fight.jpg" alt="A fighting penalty"></td>
  </tr>
  <tr>
    <td><img src="docs/images/screenshots/celebration.jpg" alt="Players celebrating a goal"></td>
    <td><img src="docs/images/screenshots/main-menu.jpg" alt="The main menu"></td>
  </tr>
</table>

<sub>3x Render Scale and hi-res texture pack on Windows. The fighting penalty was captured with an earlier version.</sub>

## Features

| | |
| --- | --- |
| **Online play** | Up to 4 players on up to 4 PCs, Windows and Linux together, with a lobby and chat |
| **Phone chat** | Scan a QR code and chat from your phone's browser; there is no app to install |
| **Four controllers** | Xbox, PlayStation, Switch and most other pads, with rumble; plug them in while you play |
| **Widescreen** | 16:10, 16:9, 21:9 or your whole screen, never stretched: more of the rink on the ice, and menus that fill the screen |
| **Borders** | Six pictures for the space beside a 4:3 picture, or your own PNG |
| **Button icons** | The game shows the buttons of what you play with: keyboard, Xbox, PlayStation or Nintendo |
| **Extras and cheats** | Skip the intros, stronger ice reflections, big heads, unlimited turbo and more |
| **Sharper picture** | 1x to 5x the Xbox's resolution, SMAA Ultra anti-aliasing, up to 16x anisotropic filtering |
| **Hi-res textures** | Optional pack of about 6,200 textures at 4x size: ice, boards, logos, jerseys and faces |
| **Frame rate** | 30, 60 (original), 120, 144, 240 or uncapped; the game's speed stays the same |
| **Settings in the game** | Press F1, or hold Back and press Start; everything applies while you play |
| **Portable** | Saves, settings and logs stay in the game's own folder; delete it to remove the game |

<p align="center">
  <img src="docs/images/screenshots/comparison.jpg" alt="The same faceoff at the original Xbox quality and at 3x with hi-res textures and SMAA Ultra" width="100%">
  <br><sub>The same moment of the same match: original quality, and 3x with the texture pack and SMAA Ultra.</sub>
</p>

## Download

Get the files from the [latest release](https://github.com/dalves408/nhlhitz2003recomp/releases/latest).

| How you play | Download |
| --- | --- |
| **Windows** | `NHLHitz2003-Setup-1.0.5.exe` |
| **Linux** | `NHLHitz2003-1.0.5-Linux-x64.AppImage` |
| **Android** | `NHLHitz2003-1.0.5-Android-arm64.apk` |
| **RecompLauncher on Windows** | `NHLHitz2003-1.0.5-Windows-x64.zip` |
| **RecompLauncher on Linux** | the same AppImage (the launcher picks it; the `.tar.gz` holds a copy) |

What changed: [1.0.5 release notes](docs/RELEASE-1.0.5.md). Older versions: [1.0.4](docs/RELEASE-1.0.4.md), [1.0.3](docs/RELEASE-1.0.3.md),
[1.0.2](docs/RELEASE-1.0.2.md), [1.0.1](docs/RELEASE-1.0.1.md).

| You need | Windows | Linux |
| --- | --- | --- |
| **System** | Windows 10 or 11, 64-bit | x86-64 with glibc 2.35 or newer (Ubuntu 22.04, Debian 12, Fedora 36, SteamOS 3.5 and later) |
| **Graphics** | Direct3D 11 | OpenGL 3.3 driver |
| **Disk** | About 2 GB, and about 3 GB more for the hi-res textures | Same |
| **Game** | Your NHL Hitz 20-03 (USA) disc image (ISO or XISO) or extracted game folder | Same |

## Install

**Windows**

1. Run Setup. It is unsigned: if Windows SmartScreen stops it, choose **More info**, then **Run anyway**.
2. Choose a folder, then your disc image or game folder.
3. Tick what you want: a desktop shortcut, the hi-res textures, open firewall ports for hosting online games.
4. Start **NHL Hitz 20-03** from the Start menu.

**Linux**

1. Make the AppImage executable (`chmod +x NHLHitz2003-1.0.5-Linux-x64.AppImage`) and open it.
2. Choose a folder and your disc image or game folder. Everything else it needs is inside the AppImage.
3. Open the AppImage in that folder to play.

**Android** (new: tried on two devices so far)

1. Copy your disc image (ISO or XISO) to the phone or tablet. You need Android 10 or later on a 64-bit ARM device with
   OpenGL ES 3.2, and about 4 GB free while the game is copied.
2. Open the APK. Android asks once to allow installing from your browser or file app.
3. Start **NHL Hitz 20-03** and choose the disc image. You can delete the image afterwards.
4. Play with the buttons on the screen or a controller. The gear opens the settings; with a controller, touch the screen to
   see it.

Update by installing the newer APK over the old one. Uninstalling the app also deletes its saves.

**Updating on Windows and Linux:** choose the folder the game is already in. Game files, saves and settings are kept, and you do not need the disc.

## Play online

<table>
  <tr>
    <td><img src="docs/images/screenshots/lobby.jpg" alt="The online lobby with four players and chat"></td>
    <td><img src="docs/images/screenshots/phone-code.jpg" alt="The QR code for chatting from a phone"></td>
  </tr>
</table>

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

<img src="docs/images/screenshots/phone-chat.jpg" alt="The chat page on a phone" width="230" align="right">

In the lobby or an online game choose **PHONE CHAT**, or press **Y** on a controller, and scan the QR code with your phone's
camera. The chat opens in the phone's browser.

- The phone must be on the same network as the PC.
- The link carries a random code, so only people who have the link can use it.
- The page stays connected when the lobby turns into the game.
- Quick replies such as "gg" and "one more?" are one tap away.

<br clear="right">

## Settings

Press **F1** in the game, or hold **Back** and press **Start** on controller 1. Changes apply at once and are saved.

<p align="center"><img src="docs/images/screenshots/f1-settings.jpg" alt="The settings menu over a match" width="70%"></p>

| Setting | Choices |
| --- | --- |
| **Render Scale** | 1x (640x480, the Xbox's own) to 5x (3200x2400) |
| **Fullscreen** | On (borderless) or Off |
| **Picture** | 4:3 (original), 3:2, 16:10, 16:9, 21:9, Whole screen (all show more of the rink at both sides) or Stretched 4:3 |
| **Border** | A picture beside the game where there is room, or Off. Your own: see `borders/README.txt` |
| **Button icons** | Auto (follows what you play with), or one kind of keyboard or controller |
| **VSync** | On by default: without it a fast camera pan judders |
| **Frame Rate** | 30, 60 (original), 120, 144, 240 or uncapped |
| **SMAA Ultra** | On or Off: smooths jagged edges |
| **Sharpening** | Off, Low, Medium or High |
| **Anisotropic filter** | Off to 16x: keeps the ice and boards sharp at a distance |
| **Hi-res textures** | On or Off, also with **F8**; needs the texture pack and Render Scale 2x or higher |

The **EXTRAS** tab beside it has:

| Extra | Choices |
| --- | --- |
| **Skip intro movies** | Goes straight past the company movies and the opening movie |
| **Ice reflections** | Game's own, Stronger or Mirror |
| **Ice spray** | Normal, More or A lot |
| **Players on the bench** | Shown or Hidden, which is less work for a slow PC |
| **Cheats** | Big heads, unlimited turbo, bulldozer puck, fights, puck size, trail, glow and shadow, empty stands |

Ice spray, hidden benches and the cheats are off in an online game, and the cheats never change your saved options.

The separate **Settings** program has the same options, and also changes the keyboard, chooses which kinds of hi-res textures are used, and
opens or closes the Windows Firewall ports.

<details>
<summary><b>See the Settings program</b></summary>
<br>
<table>
  <tr>
    <td><img src="docs/images/screenshots/app-video.png" alt="Settings program, Video page"></td>
    <td><img src="docs/images/screenshots/app-controls.png" alt="Settings program, Controls page"></td>
  </tr>
  <tr>
    <td><img src="docs/images/screenshots/app-textures.png" alt="Settings program, Textures page"></td>
    <td><img src="docs/images/screenshots/app-online.png" alt="Settings program, Online page"></td>
  </tr>
</table>
</details>

## Hi-res textures

The optional pack replaces about 6,200 of the game's textures with versions at 4x size. It is a 1.85 GB download and takes about 3 GB
installed. Tick it in Setup, or on Windows add it later with the
[separate texture add-on](https://github.com/dalves408/nhlhitz2003recomp/releases/tag/texture-pack-v1.0.1). It shows at Render Scale 2x or higher.

## Controls

Controllers need no setup. Each one gets its own port, up to four, and they can be plugged in or removed while the game runs.
The keyboard shares port 1, and its keys can be changed in the Settings program:

| Keyboard | Xbox controller |
| --- | --- |
| Enter / Backspace | Start / Back |
| Z / X / C / V | A / B / X / Y |
| Arrows | D-pad |
| W A S D / I J K L | Left / right stick |
| Q / E | White / Black |
| 1 / 3 | Left / right trigger |

| Key | In the game |
| --- | --- |
| **F1** | Settings and online play |
| **F8** | Hi-res textures on or off |
| **F11** | Full screen or window |
| **Esc** | Quit, after asking |

## Saves, logs and help

Everything is in the install folder's `data` folder: saves, settings, keys and logs. The first start of 1.0.4 moves saves and settings there from
where older versions kept them. If the install folder cannot be written, Windows uses `%LOCALAPPDATA%\NHLHitz2003` instead.

If something goes wrong, open an [issue](https://github.com/dalves408/nhlhitz2003recomp/issues) or ask on
[Discord](https://discord.gg/3PEbG27wYU), and attach the newest files from `data/logs`.

## Build from source

The recompiled game code is generated from your own disc, so it is not in this repository. The ISO, its extracted files, the XBE and the
generated C are never committed.

<details>
<summary><b>Windows build steps</b></summary>

### Requirements

- Windows 10/11 x64, a D3D11 GPU
- Visual Studio 2022 (or Build Tools) with the C++ workload and its "C++ Clang Compiler for Windows" component
- CMake 3.20+
- Python 3.12 with `capstone` 5.0.7 (`pip install capstone==5.0.7`)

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

</details>

**Linux:** see [docs/LINUX.md](docs/LINUX.md) and the [packaging notes](native/installer/linux/README.md).

<details>
<summary><b>Technical notes</b></summary>

- Windows uses D3D11, XAudio2 and SDL3 (controllers); Linux uses OpenGL and SDL3.
- [RecompLauncher integration](docs/RECOMPLAUNCHER.md)
- [Windows texture performance](docs/WINDOWS_TEXTURE_PERFORMANCE.md) and [memory recovery](docs/WINDOWS_MEMORY_RECOVERY.md)
- [Standalone texture add-on](docs/STANDALONE_TEXTURE_INSTALLER.md), its [shared download](docs/SHARED_TEXTURE_PAYLOAD.md) and
  [how Setup recognizes the pack](docs/INSTALLER_FUTURE_FIXES.md)
- [Debug installer behavior](docs/DEBUG_INSTALLER_NAMING.md)

</details>

## Credits and licenses

- [xboxrecomp](https://github.com/sp00nznet/xboxrecomp) by sp00nznet (MIT; the APU and NV2A components derive from
  [xemu](https://github.com/xemu-project/xemu), LGPL-2.1+). Files in `native/overrides/` are modified copies of toolkit files and keep their licenses.
- [CORE-Math](https://gitlab.inria.fr/core-math/core-math) (MIT): correctly rounded math, so every PC in an online game agrees.
- [SMAA](https://github.com/iryoku/smaa) (MIT) and [SDL3](https://www.libsdl.org) (zlib).
- NHL Hitz 20-03 is © Midway. This project is not affiliated with or endorsed by Midway, the NHL, the NHLPA or Microsoft, and it distributes no
  game code or assets. The screenshots show the game running from a user's own disc; the names and logos in them belong to their owners. The
  banner, icon and menus were made for this project.
