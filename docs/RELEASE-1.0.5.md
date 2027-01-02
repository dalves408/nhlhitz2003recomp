# NHL Hitz 20-03 1.0.5 (Windows, Linux and Android)

Widescreen on the ice and in the menus, borders, button icons for your controller, a page of extras and cheats, and a fix
for the Season crash. One version number for
Windows, Linux and Android. You need your own copy of NHL Hitz 20-03 (Xbox, USA); no game files are included.

## Highlights

- **Fixed: Team Report and Standings in Season mode no longer crash the game** (issue 6).
- **Widescreen, from 16:10 to 21:9 or your whole screen:** more of the rink at both sides in a match, and menus that fill the
  screen. Nothing is stretched.
- **New: Android.** The whole game on a phone or tablet, with touch buttons or a controller.
- **Borders:** six pictures to choose from for the space beside a 4:3 picture, and you can make your own.
- **Button icons that match your controller:** keyboard, Xbox, PlayStation or Nintendo, chosen by itself or by you.
- **Extras:** skip the intro movies, stronger ice reflections, more ice spray, empty benches for slow PCs.
- **Cheats:** big heads, unlimited turbo, bulldozer puck, fights, puck size, trail, glow and shadow, empty stands.
- **Sharpening:** Off, Low, Medium or High.
- **Online games start at the main menu:** nobody has to press Start at the title screen any more.

Borders and matching button icons are on from the start. The rest is off until you turn it on. To change any of it press
**F1** in the game, or open the Settings program.

## Android

For Android 10 or later on a 64-bit ARM device with OpenGL ES 3.2. Install `NHLHitz2003-1.0.5-Android-arm64.apk`, start the
game and choose your disc image; its files are copied into the app (about 4 GB free while it copies). The gear on the screen
opens the settings; with a controller, touch the screen to see it.

- This is the first Android version and it was tried on two devices. A Moto G Stylus 5G 2024 averaged 57 to 59 pictures a
  second, a tablet with a Helio G99 about 48. On a slow device lower **Render Scale** first.
- Uninstalling the app also deletes its saves.
- Not tested: online play from Android, and cloud saves through RecompLauncher.

## Updating

Run the new Setup (Windows) or open the new AppImage (Linux) and choose the folder the game is in. Game files, saves and
settings are kept, and you do not need your disc.

**Online play:** everyone needs 1.0.5. The lobby does not mix it with 1.0.4.

## What changed, in detail

**Season**
- Team Report and Standings used a part of the game's code that was left out when it was recompiled, and the game closed. The
  build now includes it and stops if it is ever left out again.

**Picture**
- F1 > **Picture**, or the Video page of the Settings program: 4:3 (original), 3:2, 16:10, 16:9, 21:9, Whole screen or
  Stretched 4:3.
- On the ice the camera shows more to the left and right. Players, text and the score keep their shape. The score panels,
  turbo meters and shot speed sit at the edges of the wider picture, and the clock stays in the middle.
- In the menus the background art is fitted to the wider picture, and the logos in it keep their shape. So do the team logos,
  legal and loading screens. The movies are 4:3 and keep that shape, with a soft, blurred continuation at the sides.

**Borders**
- F1 > **Border**: six to choose from, or Off for plain black. They show wherever the picture leaves room.
- Your own: put a PNG in the `borders` folder. `borders/README.txt` in the game's folder tells how.

**Button icons**
- F1 > **Button icons**: Auto follows the controller or keyboard you used last, or choose Keyboard, Xbox (original), Xbox 360,
  Xbox One / Series, PlayStation 4, PlayStation 5, Switch Pro or Switch Joy-Con.
- The game's own button icons and the controller picture in its menus change with it. "PRESS START BUTTON" texts do not.

**Controllers**
- On Windows the game ignores the controllers while another program is in front.

**RecompLauncher**
- On Windows the setup step is the game program itself. Button icons follow the controller the launcher reports, and the
  OPEN FIREWALL button is not shown there, because the launcher allows nothing that needs an administrator.

**Online play**
- After START GAME every game skips the movies and races through the startup screens, as in 1.0.4, and now also goes past the
  title screen by itself. On the build PC everyone is at the main menu about 7 seconds after START GAME.

**Extras and cheats** (F1 > **EXTRAS**)
- In an online game the picture goes no wider than 16:9, so nobody sees more of the rink. Borders fill the rest.
- In an online game ice spray, empty benches and the cheats are off, so every player has the same game. The picture, sharpening
  and ice reflections are each player's own choice.
- Cheats never change your saved options.

## Files

| File | SHA-256 |
| --- | --- |
| `NHLHitz2003-Setup-1.0.5.exe` | `70f82b9d265fdac565b9d9de65e6ffefcd9ae89292192e2b6547598356853710` |
| `NHLHitz2003-1.0.5-Windows-x64.zip` | `79bf2a5d38eb8049c25ad742db35d901fbb05a6fbb70dbc2ac84f497ca98ec6c` |
| `NHLHitz2003-1.0.5-Linux-x64.AppImage` | `2b256956d929c0f44fd0e28dabeaec1e9da9ed277718ef292c9c145a08574908` |
| `NHLHitz2003-1.0.5-Linux-x64.tar.gz` | `a20ef86909c06e393627229d896487e7dddce7b30dc9fa514fba73fe81088f4c` |
| `NHLHitz2003-1.0.5-Android-arm64.apk` | `948d0d9cdaca36c19223e177167980d606257970c5875352a48401cadf1c2745` |

Linux is two files: the AppImage, and a tar.gz with the same AppImage plus `recomplauncher.json` for RecompLauncher.

Setup is unsigned: Windows SmartScreen may stop it; choose **More info**, then **Run anyway**.

## Validation

- Season: Team Report, Standings and the other Season screens opened without a crash, on Windows and Linux.
- These files: the setup step for RecompLauncher (first time, after an update, no disc, wrong disc), and an online match
  between two copies on one Windows PC, one in 4:3 and one wider: 5,700 frames, none different.
- Widescreen on Windows: startup, main menu, options, franchise, season, exhibition setup, loading, a match and the pause menu.
  On Linux: startup, choosing teams and players, loading, and the start of a match. Not every menu was opened.
- Android, this file: a clean install on a tablet, choosing the disc image, a match by touch, the settings, and a second start.
- Not tested with a real controller: ignoring the controllers while another program is in front.
- Not confirmed in play: **bulldozer puck** and the **fights** limit. Please report how they work for you.
