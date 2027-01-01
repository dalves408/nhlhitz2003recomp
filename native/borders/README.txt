NHL HITZ 20-03 - BORDERS
========================

A border is the picture around the game when the game's picture does not fill your screen: with 4:3 on a widescreen
monitor, for example, it fills the two black bars at the sides.

CHOOSING ONE
  In the game press F1 (on a controller: hold Back and press Start; on a phone or tablet: the Back button), then:
    Picture   4:3, 3:2, 16:10, 16:9, 21:9, Whole screen or Stretched 4:3
    Border    one of the pictures in this folder, or Off for plain black
  The same two lines are in the Settings app. "Whole screen" and "Stretched 4:3" leave no room, so no border shows.

MAKING YOUR OWN
  1. Draw a picture and save it as a PNG file.
     Best size: 2520 x 1080 (or exactly twice that, 5040 x 2160, for a 4K screen). Up to 8192 in either direction works.
  2. Give it the name you want to see in the menu: "My Team.png" shows up as "My Team".
  3. Put it in the "borders" folder:
       Windows   the "borders" folder next to nhl_hitz_2003.exe
       Linux     the "borders" folder in the game's data folder (the one that also holds settings.ini)
       Android   Android/data/org.nhlhitz2003.recomp/files/data/borders
  4. Start the game again and pick it under Border.
  A file of yours with the same name as one that came with the game is used instead of it. Files are listed by name, so
  a number in front ("1 My Team") decides the order. To remove one, delete its file.

WHAT GOES WHERE
  The picture is centred and covers the whole screen; what does not fit is cut off at the edges, never squeezed. The game
  is then put on top of the middle. In a 2520 x 1080 picture, with the game at 4:3:

        0        300  396   540                            1980  2124 2220       2520
        |---------|----|-----|------------------------------|-----|----|----------|
        |  only 21:9   | seen|                              | seen|  only 21:9    |
        |   screens    | on  |     covered by the game      | on  |   screens     |
        |              |every|                              |every|               |
        |              |wide |                              |wide |               |
        |---------|----|-----|------------------------------|-----|----|----------|
                  ^ 16:9 screens begin here
                       ^ 16:10 screens begin here

  - Put what matters, a logo or a name, at 400 to 530 from the left and the same distance from the right.
  - Fill everything else too. When the game is shown at 16:9 on a 16:10 or 4:3 screen, the free room is at the top and
    bottom instead, and the picture's upper and lower edge show.
  - The game adds a thin soft shadow around its own picture, so you need not draw one.
  - See-through parts of a PNG are shown black.
  - If a border stays black, the file could not be read: open it in a picture program and save it as PNG again.

The six borders that come with the game were drawn for it by a small program (scripts/make_borders.py in the source
code); start from one of them if you like. If you share a border, share only pictures you made or may pass on.
