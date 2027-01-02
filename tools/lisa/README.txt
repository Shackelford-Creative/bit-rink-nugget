@GAME@ for the Apple Lisa

A retro hockey game for a Lisa 2/10 with 2 MB, running Nugget Linux from its hard disk.

What you need

  - nugget-lisa.image, Nugget Linux's hard disk for the Lisa. Look for it with its releases,
    or make it with its lisa/make-lisa.sh: https://github.com/ActionRetro/nugget-linux
  - a Lisa with a ProFile emulator that takes such images, or an emulated Lisa
  - Python 3 on a modern computer, for the next step

To put the game on the disk

    python3 add.py nugget-lisa.image

makes nugget-lisa-@FILE@.image, the same disk with the game in its Games folder. Your own
disk is only read, and what you have saved on it is kept in the new one. Use the new one in
its place. The same command brings a new version of the game to a disk that has an old one.

To play

Open the ProFile, then Games, then @GAME@. Skate with W A S D or the arrows on the keypad,
and hold them down. Space shoots, X passes, C asks for a pass back, G pulls the goalie,
P or a click pauses, Q quits. T in the menu is a speed test: on a real Lisa we would like a
photo of its results.

"@GAME@ Art" is the pictures, and has to stay with the game in Games. There is no sound.
So far this has only run on an emulated Lisa.
