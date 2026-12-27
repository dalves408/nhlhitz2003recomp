# NHL Hitz 20-03 1.0.4 (Windows and Linux)

Online play for up to four players, chat from your phone, every controller you plug in, and a new look. One version
number for Windows and Linux. You need your own copy of NHL Hitz 20-03 (Xbox, USA); no game files are included.

## Highlights

- **Play online**, up to four players on up to four PCs, Windows and Linux together, with a lobby and chat.
- **Chat from your phone:** scan a QR code; there is no app to install.
- **Up to four controllers:** Xbox, PlayStation, Switch and most others, with rumble. 1.0.3 only used one.
- **Open the Windows Firewall ports** for hosting from Setup, Settings or the F1 menu.
- **A new look** for Setup, Settings and the in-game menus, and **SMAA Ultra** anti-aliasing with one On/Off switch.
- **Portable:** saves, settings and logs are in the game's own `data` folder. Every launch keeps a log.
- **Linux: one AppImage** with everything inside, on systems from Ubuntu 22.04 on.

## Updating from 1.0.3 or earlier

Run the new Setup (Windows) or open the new AppImage (Linux) and choose the folder the game is in. Game files, saves and
settings are kept, and you do not need your disc. The first start moves saves and settings into the game's `data` folder.
RecompLauncher on Linux asks for the disc image once more.

## Play online

1. Everyone installs 1.0.4: the lobby only accepts the same version.
2. In the game, press **F1** and choose the **ONLINE** tab. Set your name and **Players on this PC** (1 to 3).
3. One player sets **Play as** to **Host** and chooses **OPEN LOBBY**. The host is player 1.
4. The others set **Play as** to **Join a friend**, use **FIND HOST** or type the host's address, and choose **JOIN LOBBY**.
5. When everyone is there, the host chooses **START GAME**. Every game restarts into the online game.

The host's saves are used, and the guests' own saves are not touched. F1 does not pause an online game; **LEAVE ONLINE** on
the same tab goes back to playing offline.

- **Firewall (Windows):** only the host, and anyone using phone chat, needs it open. Tick the box in Setup, or use
  **OPEN FIREWALL PORTS** on the Settings program's ONLINE page (**OPEN FIREWALL** in the F1 menu), or choose **Allow** when
  Windows asks.
- **Over the internet:** the host's router must forward UDP port **27620** to their PC, or everyone joins the same VPN, such
  as Tailscale. Joining needs nothing. Home-network play is tested, and so
  is a short match over Tailscale between two networks. **Port forwarding has not been tested yet.**
- **Speed:** all PCs run the match together, so the slowest one sets the pace.
- **When a connection drops,** a screen counts the wait and lets you keep waiting, play on or leave.
- **Phone chat:** in the lobby or the online game choose **PHONE CHAT** (or press **Y** on a controller) and scan the code. The
  phone must be on the same network as the PC.

## What changed, in detail

**Online play**
- Every PC runs the whole game and only the controllers' input travels, so nothing is streamed. The PCs stay in step frame by
  frame; Windows and Linux compute exactly the same thing thanks to [CORE-Math](https://gitlab.inria.fr/core-math/core-math)
  (MIT, built in) in place of each system's own sine, cosine and similar functions.
- The PCs compare notes as they play. The log (`data/logs/play.log`) says when they disagree.
- UDP port 27620, changeable on the ONLINE tab. FIND HOST looks on the home network and on VPNs such as Tailscale and NetBird.
- Phone chat is a small web page served by the game on the next port up (TCP 27621), only while you use it. Its link carries
  a random code, and requests without that code are refused.

**Windows Firewall**
- The Setup box is unticked by default. Windows asks for administrator approval, because only an administrator may change
  the firewall; the game itself never runs as administrator.
- Two rules for this game's program only: UDP for the online game, and TCP from the local network for phone chat. They cover
  public networks too, since Windows often marks a home network as public. An old rule that blocks the game is switched off.
- **CLOSE FIREWALL PORTS** in Settings takes them away. Do that before you delete or move the game's folder.
- Routers and other firewall or antivirus programs are not changed.

**A new look, in the style of the game** (as Halo 2 Recomp did with its manuals): Settings (config.exe), the
in-game Esc and F1 menus and Setup now share one look taken from NHL Hitz 20-03's menus, manual and cover -- the
menus' deep blue with a faint rink seen from above and the cover's fire along the bottom, the manual's gunmetal
header plates with a chrome rim, white heavy-italic titles, yellow for what is selected, buttons that light up
in fire orange, and the A/B buttons in their colours in the in-game help bar. The puck and a chrome, fire-filled
HITZ 20-03 sit at the top. All of it is original art drawn by `scripts/make_ui_art.py`; nothing is taken from the
game. On Linux the AppImage's Setup, Settings and F1 menu use the same art and colours.
- Settings is drawn by the program itself now (`native/ui/hitz_ui.c`, shared with the game's overlays): mouse
  and keyboard both work (Ctrl+Tab or Page Up/Down change page, arrows choose and change, Enter changes a key,
  Delete clears it, Ctrl+S saves). Its VSync default matches the game's (On).
- Windows Setup and the texture add-on use Inno Setup's dark style with the same art behind every page.

**More controllers (SDL3)**
- Windows: every controller -- Xbox, PlayStation (DualShock 4, DualSense), Switch and most other pads -- is read
  through SDL3 (`SDL3.dll` is installed beside the game), the same way as on Linux; the player no longer uses
  XInput. Pads take ports 1-4 in the order they are found and can be unplugged and replugged. Rumble goes through
  SDL on every pad (a pulse lasts at least 250 ms; `RECOMP_RUMBLE_MIN_MS`, 0 = off). The in-game overlays read
  controller 1 through the same layer. (Debug builds' xrdbg kit still checks XInput to log pad plug/unplug.)
- Linux: the player is built on SDL3 (`libSDL3.so.0` 3.4.20 ships beside it). Every pad comes from SDL3, can be
  hot-plugged, and rumbles. `-DHITZ_SDL3=OFF` still builds the SDL2 player.
- Several controllers at once: every connected pad gets its own controller port in the game (ports 1-4, plugged in
  and out as pads come and go), so a second pad works as player 2 right away. Before, the game had only port 1,
  so with two pads connected only the first one SDL found worked. When the pad on port 1 is unplugged, the next
  connected pad moves into port 1. `RECOMP_USB_HOTPLUG=0` or a fixed `RECOMP_USB_PADS` restores the old behaviour.
- Hold Back (Share) and press Start (Options) opens the settings menu on Linux too, as on Windows.
- This answers the 1.0.3 report "only one controller works" (Xbox, DualSense and Steam controllers tried): 1.0.3
  gave the game a single controller port, whatever was plugged in.
- Slow starts: the game's controllers (and the keyboard, which shares port 1) are given 120 s to start instead of
  6 s, so a slow first start no longer leaves the game without any input.

**Every launch keeps a log (Windows).** 1.0.0-1.0.3 for Windows wrote none. `data\logs\play.log` is the latest
launch, as on Linux; earlier ones are kept as `play-<date>-<time>.log` (the newest 9). It starts with the version,
Windows, CPU, memory and settings, notes controllers and why the game closed, and stops at 32 MB. A crash adds a
`[CRASH]` block and a small `crash-<date>-<time>.dmp` beside it (no save data or game files in it). Nothing is sent
anywhere. Debug builds keep their logs and dumps in `data\debug`, no longer in `%LOCALAPPDATA%`.

**RecompLauncher's new SDK rules**
- Everything the game writes under the launcher goes to its data folder (`<install>/recompdata`): saves, settings,
  logs, caches, and on Linux the game files. The launcher's save backups and cloud saves bring earlier saves over;
  settings start from the defaults once, and on Linux Easy Setup asks for the disc image once more.
- Linux: the launcher now unpacks the AppImage and runs it as a plain folder. 1.0.3 did not know that way of
  starting and kept its files in the home folder, outside the launcher's. The manifest is now inside the
  AppImage as well.
- The setup step finishes without the disc image when the game files are already there (it runs after every
  update), says what is wrong with a refused copy, and clears up after a cancelled setup.
- Big Picture mode always starts full screen; the game's page has an Open Logs Folder button.

**SMAA Ultra replaces MSAA** (Windows and Linux): the "Anti-aliasing" choice of Off/2x/4x/8x MSAA in Settings,
the F1 menu and RecompLauncher is now one **SMAA Ultra** switch, On or Off (Off for new installs). SMAA smooths
jagged edges after the picture is drawn, at the Render Scale's size and before it is fitted to the window, so it
works the same at every Render Scale. It uses the SMAA reference
shader and lookup tables (Jimenez et al., MIT, `native/src/smaa`), built into the player; the game's own render
targets are only read. A settings file that had MSAA on starts with SMAA on (`settings.ini [display] smaa=0/1`;
the old `msaa=` value is no longer used). `RECOMP_SMAA=0/1` overrides it; developers can still turn on MSAA with
`RECOMP_D3D11_MSAA` / `RECOMP_GL_MSAA`.

**VSync on by default** for new installs on both platforms (and in the RecompLauncher settings). A settings file
that already exists is left alone, so players who turned VSync off keep their choice.

**Portable game, no uninstaller**
- Everything the game writes is in `<install folder>\data` (Linux: `<install folder>/data`): saves, settings,
  keymap, shader cache, logs and the texture download cache.
- Windows Setup no longer registers an uninstaller or an Installed Apps entry, and removes the entry a 1.0.x Setup
  left. It finds an existing install through `version.txt` (written by this Setup), the old registry value, or the
  default folder, and deletes old `unins000.*` files.
- On the first start, saves and settings from `%LOCALAPPDATA%\NHLHitz2003` (Linux: `~/.local/share/nhlhitz2003`)
  are moved into `data`. A file in both places keeps the newer copy; the older one goes to
  `data\old-appdata-backup` (Linux: `data/old-folder-backup`). Nothing is deleted. The shader cache and download
  cache stay behind, and so do old debug-build logs.
- If the install folder cannot be written (for example under Program Files), Windows falls back to
  `%LOCALAPPDATA%\NHLHitz2003` as before.
- Linux: `uninstall.py` is no longer packaged; the AppImage keeps only `.nhlhitz2003-folder` beside itself.

**One name: "NHL Hitz 20-03"**, as on the game's own box
- Windows: Setup, the Start menu group and shortcuts, the game and Settings windows, messages and file details.
  The install folder stays `C:\Games\NHL Hitz 20-03`. The texture add-on also looks there now, because Setup no
  longer leaves a registry entry.
- Linux: the window title is "NHL Hitz 20-03" (it was "NHL Hitz 2003 — Linux" followed by frame-rate numbers;
  `RECOMP_GL_TITLE_STATS=1` brings the numbers back for developers); menu entries, Settings and Setup use the name,
  and a fresh install suggests `~/Games/NHL Hitz 20-03`. An existing install is found where the AppImage recorded it.
- File names (`nhl_hitz_2003.exe`, `NHLHitz2003-…`), the data folders and the RecompLauncher id are unchanged.

**Texture download deleted by default:** after a successful install with a downloaded texture pack, Setup
(Windows game Setup and texture add-on, and Linux) asks whether to keep `texture.bin`; **No** is now the default
button, and silent or windowless installs delete it (`/KEEPTEXTUREBIN=1` keeps it on Windows). A `texture.bin` you
put beside Setup is never deleted.

**Fixes**
- Windows: the Esc/F1 overlay window is recreated if its owner is no longer the game window, so it can no longer
  stay invisible while the game is paused.
- Linux: the mouse pointer is hidden over the game (and locked to the window in full screen).
- Building from source: `main` did not build on Windows after the Linux merge (POSIX `clock_gettime`/`nanosleep` in shared code); the
  idle-wait and profiling timers now have Windows versions.
- Debug builds: `[RUMBLE] guest report ... -> host rc`, `[PAD-PERF]` and `[OVERLAY]` logging.

## Files

| File | SHA-256 |
| --- | --- |
| `NHLHitz2003-Setup-1.0.4.exe` | `8f81d8cde8e667c1526b744642c8d6cfc6969696edc9c2fffe2df20a2c713367` |
| `NHLHitz2003-1.0.4-Windows-x64.zip` | `ab51e4145e09db3ee3d13aec34bf185b5aadeaec8dcaf359d5b7c16933b8d7dc` |
| `NHLHitz2003-1.0.4-Linux-x64.AppImage` | `d323593e696eeb84fde91c46d970d88f31c2cba1c187ab57dfede3de26be1099` |
| `NHLHitz2003-1.0.4-Linux-x64.tar.gz` | `c236397397db7f04f4ef08f7dde6120e1d7c7d77d5c56a9820d145dfe172bd10` |

Linux is two files: the AppImage, and a tar.gz with the same AppImage plus `recomplauncher.json`.
The AppImage runs on its own: it needs x86-64 Linux with glibc 2.35 or newer (Ubuntu 22.04, Debian 12, Fedora 36,
SteamOS 3.5 and later; 1.0.3 needed 2.38) and an OpenGL 3.3 driver, nothing
else. Python 3.12 with Tk (for Setup and Settings), SDL3 3.4.20, libepoxy, libpng, libcrypto and 7-Zip (for the texture
pack) are inside, with their licenses. 1.0.3 needed the system's Python and Tk, and Setup stopped with
"No module named 'tkinter'" where `python3-tk` was not installed.

**One AppImage, no scripts (Linux):** opened from a folder that holds an installed game, the AppImage starts the
game; opened anywhere else it opens Setup. Setup installs into the AppImage's own folder (the default when that
folder holds nothing else), into any empty folder you pick (a folder holding only Setup's own files, such as a
leftover `data`, counts as empty), or over an existing install, and copies the AppImage there when installing
elsewhere. The install is staged inside the chosen folder, so a folder under a read-only parent works. No
`play.sh`/`settings.sh` are installed; menu entries run the AppImage with `--play`/`--settings`, and an update
removes the scripts and other program files an older Setup left (only files still unchanged).
- Fixed: the Linux player looked for its shaders at the build machine's path and stopped with
  `[GL-FATAL] read fragment shader` on every other PC. It now finds them beside itself (`HITZ_SHADER_DIR` still
  overrides).

**RecompLauncher on Linux:** the launcher unpacks the AppImage into its own folder, runs `--prepare --game=<disc>` to
import the game into its data folder and starts it with `--play`. Everywhere else saves, settings and logs go to
`<game folder>/data`.

**Licenses:** Windows Setup and the ZIP now install a `LICENSES` folder (SDL3, SMAA, CORE-Math, xxHash, xboxrecomp), as the
AppImage already had.

Setup is unsigned: Windows SmartScreen may stop it; choose **More info**, then **Run anyway**.

## Validation

Online play, 2026-12-27, with test packages of the same source (the Windows ZIP's game and the AppImage) unless noted:
- AppImage host on a laptop (Nobara 44) and the Windows game on another PC, over the home network: lobby, restart, saves sent
  over, and a match of 5,880 frames in step, apart from three single-frame differences that cleared themselves.
- Four players, development and release builds: four copies on one PC, and three copies on two PCs with two players sharing
  one. A PC cut off in the middle and a player leaving were handled as described above.
- The final 1.0.4 packages, AppImage host and Windows guest on two different networks over Tailscale: 5,220 frames in step,
  apart from one single-frame difference that cleared itself. Phone chat worked there too, before and in the game.
- The longest match so far was about a minute and a half of play.
- Phone chat: the QR codes from the Windows and Linux screens decode; a script acting as the phone sent and read messages over the
  network, before and after the restart; a wrong code is refused.
- Fixed on the way: starting an online game from the AppImage crashed, because the restart unmounted the AppImage it was
  running from.
- Firewall: opening and closing from Settings, with approval, added exactly the two rules and removed them again
  (checked in Windows' own firewall log).

Done on the build PC, for the rest of 1.0.4:
- Builds: Windows release (`NHL_RELEASE=ON`, SDL3), Windows debug kit, Windows developer build, Linux SDL3 and
  Linux SDL2 (`-DHITZ_SDL3=OFF`), all without errors.
- `recomplauncher.json` for Windows and Linux: 0 errors against the official schema.
- Windows data-folder move: 14 checks with fake folders (move, newer-wins, backup with folder level, cache and
  logs left behind, marker, second run a no-op).
- Linux `play.sh` move: the same 14 checks in a throwaway HOME, plus the log in `data/logs` and the data folder
  handed to the game.
- Windows release player, isolated folder with a fake `%LOCALAPPDATA%`, 20 s: runs, loads `SDL3.dll` and XInput,
  writes only to `data` (fresh `settings.ini` has `vsync=1`), nothing in AppData.
- Linux SDL3 player in WSLg (software OpenGL), 30 s: SDL3 audio through PulseAudio, OpenGL 4.5, pointer hidden,
  `libSDL3.so.0` loaded from beside the player, only the portable data folder written (`vsync=1`).

- Linux packages: the tar.gz holds only the AppImage and `recomplauncher.json`; the AppImage holds the SDL3 player with `libSDL3.so.0` and its license, the
  portable `play.sh`, and no `uninstall.py`, game data or debug files.
- End to end in throwaway homes, with the real extracted game: the Standalone AppImage (`--prepare` into an empty
  folder, then `--play` for 30 s) and the RecompLauncher layout (unpacked tar.gz, `--prepare`, then `--play`).
  Both imported 484 game files, started with SDL3 audio and OpenGL, and wrote saves, settings (`vsync=1`), logs and
  cache only to the expected `data` folder; nothing went to `~/.local/share` or `~/.cache`.

- The final AppImage with the system's Python, Tk/Tcl, 7-Zip, libepoxy, libXft and libXss hidden: the Setup
  window opens, the Settings window opens, `--prepare` imports the real game, `--play` runs 25 s with sound, and
  Python, Tk, 7-Zip and the player's libraries all load from inside the AppImage.
- Install and launch flows with the final AppImage, with the build PC's source tree and the system Python, Tk,
  7-Zip and libepoxy hidden: install into the AppImage's empty folder (no copy) and open it -> the game runs;
  install from a cluttered Desktop into an existing `~/Games/NHL Hitz 20-03` holding a leftover `data` -> the Desktop
  AppImage opens Setup and the installed copy runs the game (OpenGL up, shaders found); a folder under a read-only
  parent; a folder with other files refused; an old install's `play.sh`, `settings.sh`, `icon.png` and README removed
  while a user file stayed; menu entries run the AppImage directly.
- Rumble in the game (no pad attached, so the host call fails with "not connected"): from a fresh start a hit in an
  Exhibition game sent a full-strength pulse to pad 1, and turning Vibration on under Options > Controllers sent the
  test pulse to pad 1. The game's per-pad vibration flag was on from the start.

Added 2026-12-27, with the packages listed above or the same source:
- Windows release player: a normal close and a forced crash each leave their log (about 880 lines for 35 s) in the
  data folder, the crash with its `[CRASH]` block and `.dmp`; old saves and settings from a fake `%LOCALAPPDATA%` moved in.
  The debug build keeps everything in `data\debug`.
- As the launcher starts it (its environment variables, not the launcher app itself), Windows player and Linux
  AppImage: setup step, setup step again without the disc, a wrong disc, then Play. Everything went to `recompdata`;
  on Linux (Nobara 44, a Dell E6440) no program file was added or changed.
- Two controllers: on Windows with two simulated SDL pads (developer build) the team screen shows User 1 and User 2.
  On Nobara with two simulated Xbox 360 pads (AppImage), player 1 picked the away team, player 2 the home team, and both
  went to Ready.
- The Linux build runs on that PC's real graphics driver with SMAA on; 1.0.4 is built on Ubuntu 22.04 and needs
  nothing newer than glibc 2.35.

Not yet tested (needs real hardware or a test PC):
- Online through a forwarded router port, a full online match, and phone chat with a real phone.
- The firewall box in Setup and the F1 button through to the end, and switching off an old rule that blocks the game.
- An Xbox pad and a PlayStation pad on Windows: menus, rumble, unplug/replug, F1 and Back+Start.
  Open from the first test (XInput + SDL build): no rumble felt from a PlayStation 4 pad until Vibration was
  turned off and on again, and none at all from an Xbox pad. The game sends the rumble (see above); the
  controller layer is now SDL3 only, so retest both pads with this build (the debug Setup logs every rumble).
- Real pads on Linux, and two or more real pads on either system.
- Fresh install and update-over-1.0.3 with the new Setup on a test PC: no Installed Apps entry, the old entry
  removed, saves moved.
- The packages in the real RecompLauncher app.
- When the Linux SDL3 player was stopped by `timeout` after 30 s it dumped core once; under gdb the same stop
  exited cleanly. Check a normal window close on real Linux.
