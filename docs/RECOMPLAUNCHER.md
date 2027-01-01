# RecompLauncher packaging

The rules are RecompLauncher's own: [DEVELOPERS.md](https://github.com/elripalda/RecompLauncher/blob/main/docs/DEVELOPERS.md)
and [ADD-SUPPORT.md](https://github.com/elripalda/RecompLauncher/blob/main/docs/ADD-SUPPORT.md). Read both again before a
release: they change often. This describes the state checked on 2027-01-01.

- **Where the file is:** at the top of the Windows ZIP, at the root of the AppImage, and in the Linux tar.gz.
- **Copy:** `inputs` with one `game` input (the old top-level `game` field is deprecated).
- **Data:** everything the game writes goes to `{data}` (`<install>/recompdata`), passed as `RECOMPLAUNCHER_DATA`:
  `SaveData`, `settings.ini`, `keymap.ini`, `logs`, `cache`. On Windows `native/overrides/nhl_data_dir.h` handles it for
  every program; on Linux `native/installer/linux/appimage.py`. Under the launcher nothing is moved in from older
  folders (the launcher does not allow that; its save backups carry the saves over, so `saves` keeps its one entry).
- **Game files:** `{install}/game_files` on Windows (as in earlier versions), `{data}/game_files` on Linux.
- **Linux:** the launcher unpacks the AppImage and starts `AppRun` in a plain folder with `APPIMAGE` unset.
- **Setup step (`prepare`):** the game program itself with `--prepare --game=<copy>` (plus the destination on Windows,
  where `nhl_hitz_2003.exe` passes it on to `nhl_import.exe`). It runs again after every
  update, so with the files already there it prints `progress 1 Already built`, also without a copy (`keeps_copy`). A refused
  copy prints `wrong-input game <reason>`. What a cancelled run left is cleared at the next start.
- **Play:** `opens: game`; Big Picture mode starts full screen.
- **Controllers:** `RECOMPLAUNCHER_PAD` chooses the button icons until a controller is seen. The game ignores the
  controllers while another program is in front (the launcher's overlay uses them too).
- **No administrator rights:** the Online page's OPEN FIREWALL button is not shown under the launcher.
- **Requirements:** `system.minimum` repeats the README. Change both together.
- **Android:** the launcher takes the `.apk` from the GitHub release. Name it `NHLHitz2003-<version>-Android-universal.apk`
  (no `debug` in the name), sign every release with the same release key and raise `versionCode` each time. Cloud saves go
  through `SaveDoor.java`, our own version of the guide's "Save door" (theirs is GPL-3.0); `android_saves_shared` lets the
  phone use the PC's saves, as both keep the same `SaveData` folder.
- **Logs:** `folders.logs`, so the newest log goes with a crash report.
- **Dumps:** none listed. Redump's size and CRC-32 for this disc have not been checked, and the rules forbid guessing.

## Build and check

- Windows: `python scripts/build_installer.py --version <version> --sdk` writes the ZIP next to Setup.
- Linux: build the player and run `scripts/build_linux_test_installer.py` on Ubuntu 22.04 (glibc 2.35; the script stops
  if anything needs a newer one), with `--sdl3-lib`, `--sevenzip`, `--appimagetool` and `--appimage-runtime`.
- Validate both `recomplauncher.json` files against `https://recomplauncher.com/schema/recomplauncher.json` with `jsonschema`.
- Run the AppImage the launcher's way: `--appimage-extract`, then from another folder
  `env -u APPIMAGE RECOMPLAUNCHER=1 RECOMPLAUNCHER_DATA=<folder> squashfs-root/AppRun --prepare --game=<copy>`, then `--play`.
- In the launcher: Settings > Developers > Add a build.
