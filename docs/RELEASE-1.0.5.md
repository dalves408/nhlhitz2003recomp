# NHL Hitz 20-03 1.0.5 (Windows and Linux)

Widescreen on the ice and in the menus, a page of extras and cheats, and a fix for the Season crash. One version number for
Windows and Linux. You need your own copy of NHL Hitz 20-03 (Xbox, USA); no game files are included.

## Highlights

- **Fixed: Team Report and Standings in Season mode no longer crash the game** (issue 6).
- **Widescreen 16:9:** more of the rink at both sides in a match, and menus that fill the screen. Nothing is stretched.
- **Extras:** skip the intro movies, stronger ice reflections, more ice spray, empty benches for slow PCs.
- **Cheats:** big heads, unlimited turbo, bulldozer puck, fights, puck size, trail, glow and shadow, empty stands.
- **Sharpening:** Off, Low, Medium or High.
- **Online games start at the main menu:** nobody has to press Start at the title screen any more.

Everything new is off until you turn it on: press **F1** in the game, or open the Settings program.

## Updating

Run the new Setup (Windows) or open the new AppImage (Linux) and choose the folder the game is in. Game files, saves and
settings are kept, and you do not need your disc.

**Online play:** everyone needs 1.0.5. The lobby does not mix it with 1.0.4.

## What changed, in detail

**Season**
- Team Report and Standings used a part of the game's code that was left out when it was recompiled, and the game closed. The
  build now includes it and stops if it is ever left out again.

**Picture: Widescreen 16:9**
- F1 > **Picture**, or the Video page of the Settings program: 4:3 (original), Widescreen 16:9 or Stretched to fit.
- On the ice the camera shows more to the left and right. Players, text and the score keep their shape.
- In the menus the background art is fitted to the wider picture, and the logos in it keep their shape. So do the team logos,
  legal and loading screens. The movies are 4:3 and keep that shape, with black at the sides.

**Online play**
- After START GAME every game skips the movies and races through the startup screens, as in 1.0.4, and now also goes past the
  title screen by itself. On the build PC everyone is at the main menu about 7 seconds after START GAME.

**Extras and cheats** (F1 > **EXTRAS**)
- In an online game ice spray, empty benches and the cheats are off, so every player has the same game. The picture, sharpening
  and ice reflections are each player's own choice.
- Cheats never change your saved options.

## Files

| File | SHA-256 |
| --- | --- |
| `NHLHitz2003-Setup-1.0.5.exe` | `57b080e209db62bfafbb5bb3d8ef0b86ea737281a7c3fcfa8db4f1bf7e5af632` |
| `NHLHitz2003-1.0.5-Windows-x64.zip` | `eff04bafa64fb401f372e49631affc8c1af3a0789a679ba660d251636be0f5d4` |
| `NHLHitz2003-1.0.5-Linux-x64.AppImage` | `028b913d5c03ff0da81151d3a070e90f844957ebb73933dd6717b2ace856114f` |
| `NHLHitz2003-1.0.5-Linux-x64.tar.gz` | `f276d1c1a54037b860916407c2e979e93f1b36196dbd1035bd8045a3f7f0ee37` |

Linux is two files: the AppImage, and a tar.gz with the same AppImage plus `recomplauncher.json` for RecompLauncher.

Setup is unsigned: Windows SmartScreen may stop it; choose **More info**, then **Run anyway**.

## Validation

- Season: Team Report, Standings and the other Season screens opened without a crash, on Windows and Linux.
- Widescreen on Windows: startup, main menu, options, franchise, season, exhibition setup, loading, a match and the pause menu.
  On Linux: startup, main menu, choosing teams, and a match. Not every menu was opened.
- Online, two games on one PC, one in widescreen with every extra on and one in plain 4:3: a match of 6,600 frames, none different.
- Not confirmed in play: **bulldozer puck** and the **fights** limit. Please report how they work for you.
