# NHL Hitz 2003 1.0.4 (Windows and Linux)

One version number for both platforms; Linux files keep the `-linux` label where they have one.

## What changed

**More controllers (SDL3)**
- Windows: Xbox pads stay on XInput exactly as before. PlayStation (DualShock 4, DualSense), Switch and most other
  pads are read through SDL3 (`SDL3.dll` is installed beside the game) and take any port an Xbox pad is not using.
  SDL's own Xbox drivers are switched off so a pad never appears twice. Rumble works on both kinds (XInput pads keep
  a 250 ms minimum pulse; `RECOMP_RUMBLE_MIN_MS`, 0 = off). The in-game overlays read controller 1 through the same
  layer, so an SDL pad can drive them.
- Linux: the player is built on SDL3 (`libSDL3.so.0` 3.4.20 ships beside it). Every pad comes from SDL3, can be
  hot-plugged, and rumbles. `-DHITZ_SDL3=OFF` still builds the SDL2 player.
- Hold Back (Share) and press Start (Options) opens the settings menu on Linux too, as on Windows.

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
  cache stay behind; debug-build logs stay where the xrdbg kit writes them.
- If the install folder cannot be written (for example under Program Files), Windows falls back to
  `%LOCALAPPDATA%\NHLHitz2003` as before.
- Linux: `uninstall.py` is no longer packaged; the AppImage keeps only `.nhlhitz2003-folder` beside itself.

**One name: "NHL Hitz 2003"**
- Fresh Windows installs default to `C:\Games\NHL Hitz 2003` (it was `C:\Games\NHL Hitz 20-03`). An existing install
  in the old folder is still found and updated in place; nothing is moved. The texture add-on looks in both.
- The Linux window title is "NHL Hitz 2003" (it was "NHL Hitz 2003 — Linux" followed by frame-rate numbers;
  `RECOMP_GL_TITLE_STATS=1` brings the numbers back for developers). Shortcuts, menu entries, the Start menu group
  and the Windows window title already used the name.

**Fixes**
- Windows: the Esc/F1 overlay window is recreated if its owner is no longer the game window, so it can no longer
  stay invisible while the game is paused.
- Linux: the mouse pointer is hidden over the game (and locked to the window in full screen).
- `main` did not build on Windows after the Linux merge (POSIX `clock_gettime`/`nanosleep` in shared code); the
  idle-wait and profiling timers now have Windows versions.
- Debug builds: `[RUMBLE] guest report ... -> host rc`, `[PAD-PERF]` and `[OVERLAY]` logging.

## Files

| File | SHA-256 |
| --- | --- |
| `NHLHitz2003-Setup-1.0.4.exe` | `0023b4ab5c29e7cb505187217d18255722e74a80ed10ee55bbbfb386cb930d1d` |
| `NHLHitz2003-1.0.4-Windows-x64.zip` | `a9406481df43e6e5474db49c7e5ea16cdf4eaf42e0a1f7632cc579bf2a5aa55b` |
| `NHLHitz2003-1.0.4-Standalone.AppImage` | `9bb387be1f5f2a1b28f04ecd33b63b43f50ae0c63de0b2b01b2ba8811f8589fb` |
| `NHLHitz2003-1.0.4-Linux-x64.tar.gz` | `bef098efd26a65e158e90e6273607e427e0950bf0c51b473c500c7ed011c6039` |

The Linux files need x86-64 Linux with glibc 2.38 or newer, libepoxy, libpng16 and an OpenGL 3.3 driver; SDL3
3.4.20 is included (`libSDL3.so.0` beside the player, with its license).

**RecompLauncher on Linux:** the launcher unpacks the tar.gz into its own folder, and `prepare-game.sh` imports the
game into the AppImage's game folder as in 1.0.3. When the AppImage runs from a folder that has
`recomplauncher.json` beside it, saves, settings and logs go to that folder's `data` (where the manifest points,
`{install}/data`); everywhere else they go to `<game folder>/data`. An update through the launcher needs no
re-import.

Setup is unsigned: Windows SmartScreen may stop it; choose **More info**, then **Run anyway**.

## Validation

Done on the build PC:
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

- Linux packages: both SHA-256 files verify; the tar.gz holds the AppImage, `recomplauncher.json` (0 schema
  errors) and `prepare-game.sh`; the AppImage holds the SDL3 player with `libSDL3.so.0` and its license, the
  portable `play.sh`, and no `uninstall.py`, game data or debug files.
- End to end in throwaway homes, with the real extracted game: the Standalone AppImage (`--prepare` into an empty
  folder, then `--play` for 30 s) and the RecompLauncher layout (unpacked tar.gz, `prepare-game.sh`, then `--play`).
  Both imported 484 game files, started with SDL3 audio and OpenGL, and wrote saves, settings (`vsync=1`), logs and
  cache only to the expected `data` folder; nothing went to `~/.local/share` or `~/.cache`.

Not yet tested (needs real hardware or a test PC):
- An Xbox pad and a PlayStation pad on Windows: menus, rumble, unplug/replug, F1 and Back+Start.
- A pad on Linux; a native Linux GPU (WSL used software rendering).
- Fresh install and update-over-1.0.3 with the new Setup on a test PC: no Installed Apps entry, the old entry
  removed, saves moved.
- The Linux packages in the real RecompLauncher app and on a non-WSL distribution.
- When the Linux SDL3 player was stopped by `timeout` after 30 s it dumped core once; under gdb the same stop
  exited cleanly. Check a normal window close on real Linux.
