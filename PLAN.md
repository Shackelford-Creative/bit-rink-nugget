# Bit Rink for Nugget Linux: plan and design

Written 2027-01-01 with Claude Fable for William Shackelford. This file is the design the build follows.

## Where it stands

2027-01-01. The Macintosh version is built: both games, the shootout, pulling the goalie, the teams, the box score
and the saved record. It plays from the menu to the box score on Nugget Linux, from a floppy on an emulated Plus, SE
and Classic, and from a hard disk on an emulated Plus. 1-on-1 is over the goal of 30 frames a second; 2-on-2 is just
under it, at 27 to 30 ([tools/snow](tools/snow/README.md) has the numbers). Of the steps below, 1, 2 and 4 are done,
and so is the Mac's part of 5 and 6. The Lisa check, step 3, was passed over to get the Mac version onto a floppy
first. Version 0.1.0 came out on 2027-01-02 with the Macintosh version. Nothing has run on a real machine: that is
[issue 9](https://github.com/Shackelford-Creative/bit-rink-nugget/issues/9).

2027-01-02. William asked for the Lisa version. Nugget Linux for the Lisa now starts on an emulated Lisa 2/10 here
([tools/snow](tools/snow/README.md)), and what the Lisa can hold was measured on it. [The Lisa version](#the-lisa-version)
below is the design for it, and it replaces what the other sections guessed about the Lisa.

## Summary

Bit Rink can be ported to Nugget Linux as a new game written in C that plays by Bit Rink’s rules and draws in black and white. One set of source files builds for two machines: the 4 MB Macintosh Plus, SE and Classic that Nugget Linux names as supported, and the 2 MB Lisa 2/10, the smallest machine it runs on.

The plan treats the port as a new “1-bit look” on a new machine. Bit Rink already keeps its rules apart from its looks, and the rule that every look plays the same game carries over. Where the hardware forces a difference, it is listed under Choices for William and nothing is decided there yet.

A speed test on 2027-01-01 showed the idea holds on the Mac Plus’s processor. A 3 on 3 game with goalies used 43% of the processor at 60 frames a second, in a program of about 4 KB. That test ran in a processor simulator, not on Nugget Linux itself.

Nothing in this plan changes the Apple or web versions of Bit Rink.

## Which machines

The port targets two systems, read from Nugget Linux’s own documents on 2027-01-01.

|  | Stated supported system | Minimum system |
| --- | --- | --- |
| Machine | Macintosh Plus, SE or Classic | Lisa 2/10 |
| Where it is stated | The [README](https://github.com/ActionRetro/nugget-linux/blob/main/README.md) of release 0.6, under “What you need” | The [app guide](https://github.com/ActionRetro/nugget-linux/blob/main/sdk/README.md) and the [nugdesk branch](https://github.com/ActionRetro/nugget-linux/tree/nugdesk), which ships a Lisa disk image |
| Processor | 68000 at 7.83 MHz | 68000 at 5 MHz |
| Memory | 4 MB, a few hundred KB free with the desktop running | 2 MB, about 160 KB free for a game, measured on 2027-01-02 |
| Screen | 512 x 342, black and white, two pages for smooth animation | 720 x 364, black and white, tall pixels, one page |
| Sound | One voice | None |
| Disks | 800K floppies or a hard disk | 5 MB ProFile hard disk |
| Animation in Nugget’s own games | 15 to 24 frames a second full screen | About 9 to 18 frames a second in a window |

The reading used here is that “minimum system supported” means the Lisa 2/10, and “stated supported system” means the Plus, SE and Classic with 4 MB. The Mac boot disks stop with a message below 4 MB, so on a Mac there is no smaller setup to support. Nugget’s single-floppy disk (nugget-68k-800k.dsk) cannot open other floppies, so the game needs Nugget’s two-disk set or its hard disk version.

Nugget Linux also has newer ports in progress on the nugdesk branch: 68030 and 68040 Macs such as the SE/30, a PowerPC 601 card and the color NeXTstation. They are much faster and have far more memory, so they are not a design limit. The same C source can be built for them later, and that work is listed as an optional last step.

## What carries over and what changes

The rules carry over and the code does not. Bit Rink’s rules live in about 4,700 lines of Swift (`GameEngine.swift`, `ShootoutEngine.swift`, `EngineTypes.swift`) plus the computer players in `CPUBrain.swift`. Swift does not run on these machines, and the 68000 has no fast decimal maths, so the rules are rewritten in C with whole-number maths.

| Part of Bit Rink | In the port |
| --- | --- |
| 1-on-1, and 2-on-2 with a teammate and goalies | Kept |
| Three 1-minute periods, sudden-death overtime, then a shootout | Kept |
| Broken sticks, broken glass, pucks over the glass | Kept. The crew that puts new glass in isn’t drawn |
| Rookie, Pro and Legend | Kept |
| Fourteen teams, their names and goalies | Kept, with each crest redrawn in black and white |
| Shoot, pass, pass back, faceoffs | Kept |
| Pulling the goalie in the last 30 seconds of the 3rd | Kept |
| Box score after each game | Kept, as a text screen |
| Win, loss and overtime-loss record | Kept, by level, on the apps disk in the desktop’s own settings folder (NugPrefs), like Nugget’s own games. Not saved when that disk is locked |
| The 6-7 moment | Kept, as a message with the two numbers moving, and a tune. As in Bit Rink, only number 67 (your teammate on the Rubber Ducks) sets it off, at 6 to 7 |
| Team colors, home and away kits | Changed: one team is drawn solid and the other in outline |
| Shaded sprites, lit rink, animated crowd, resurfacer | Changed: simple black and white sprites, the same rink markings in plain lines, and a still crowd |
| Organ tunes, crowd noise and chants | Changed: short beeps and jingles on the Mac, silence on the Lisa |
| First-person shootout view | Changed: the shootout is played from above |
| Achievements and badges | Left out of the first version |
| Playoffs and the Bit Cup | Left out of the first version |
| Game Center, iCloud, purchases, watch face | Left out: these machines have no such services |

The changes to colors, pictures and sound follow from the hardware. The shootout view, achievements and playoffs are scope cuts to keep the first version small, and they are listed under Choices for William.

## Design

The game is split the way Bit Rink is: a rules part that knows nothing about the machine, and a thin part for each machine that draws, reads the controls and plays sound. The Mac and the Lisa share everything except that thin part.

| Part | What it does | Shared |
| --- | --- | --- |
| Rules (`engine.c`) | Skating, the puck, shots, passes, saves, faceoffs, periods, overtime, pulling the goalie. Takes the controls in, gives positions and events out. | Both machines |
| Shootout (`shootout.c`) | The shootout’s rules | Both machines |
| Computer players (`cpu.c`) | The CPU skaters, teammate and goalies at Rookie, Pro and Legend | Both machines |
| Game flow (`flow.c`) | Menu, team picker, difficulty, pause, intermission, box score, saved record | Both machines |
| Art (`art.c`) | Sprites, crests, the rink and the text font as black and white bitmaps, with each sprite shifted ahead of time so drawing is fast | Both machines, in two sizes |
| Mac screen (`plat_mac.c`) | Full screen, two pages swapped between frames, keys read as held or released, beeps | Mac only |
| Lisa screen (`plat_lisa.c`) | A window the desktop lends for direct drawing, one page, no sound | Lisa only |

**The rules run on a fixed clock.** The rules advance in fixed steps of 1/60 second however fast the screen draws, as Nugget’s own games do. A slow machine shows fewer frames, but the puck and skaters move at the same speed and a period lasts the same time on both machines.

**Whole-number maths.** Positions and speeds are 16-bit numbers in small fractions of Bit Rink’s own rink units, so every line, net and faceoff spot sits where it does in the current game. The rules avoid division and large multiplication, which are slow on a 68000. Directions and distances use small lookup tables.

**Drawing only what moved.** The rink is drawn once and kept in memory. Each frame puts the rink back under each skater’s old position and draws the skater at the new one. This is the method used in the speed test and in Nugget’s game example.

**Matching Bit Rink’s rules.** The same C rules also build on a modern computer with no screen. A test there plays hundreds of computer-against-computer games and compares goals, shots and save percentage per game with Bit Rink’s own engine tests. The numbers will be close, not identical, because whole-number maths rounds differently.

**Where the code lives.** The `game lives in a new open source repository of its own, apart from the Apple and web code, as William decided on 2027-01-01`. A Nugget Linux game links Nugget’s app library, which is under the GNU General Public License version 2. If the game is given to anyone, its C source would likely have to be offered under that license too. That covers only the new C code, not the Apple or web versions, so the new repository uses that license.

**The name and the look stay ours.** William decided on 2027-01-01 that the game is free to use and share, that its name and look stay his, that a changed version someone else shares must not use them, and that any official Nugget Linux repository or release may include the game. [NAME-AND-LOOK.md](NAME-AND-LOOK.md) says so.

**How those terms are written (Fable's review, approved by William on 2027-01-01).** The code is GPL version 2 only. The art (players, crests, title) is copyright Shackelford Creative, LLC, on its own terms. The name is a trademark, which is what protects a name. The design of the screens is not reserved, because the code that draws them is GPL. Three build steps follow from this, and the first two come before any release: (1) the pictures move out of the program into data it reads at the start, attached to the end of the game's file (built 2027-01-01; opens from a floppy, a hard disk and the Apps menu); (2) each release carries a source note and a source archive; (3) every source file starts with its license line. A lawyer should read NAME-AND-LOOK.md before the first release.

**Nugget Hockey, the stand-in (William, 2027-01-01).** Forking has to be easy, and the copyrighted art stays in its own files. So Bit Rink’s name and art are all in `art/`, and without that folder the same game builds as Nugget Hockey, with a name, teams and plain pictures that are all open source. [FORKING.md](FORKING.md) has the steps.

## Screen, art, controls and sound

The game’s screens follow the current Bit Rink, as William decided on 2027-01-01: the same screens in the same order, and the same upright rink with a net at the top and bottom. Bit Rink’s rink is 84 by 104 units and is drawn today at 168 x 208 pixels. The port draws it at three times the units, 252 x 312, which fits both screens whole, so nothing scrolls. The scoreboard, crests and key hints sit beside the rink, much like the iPad’s sideways layout. The speed tests used a sideways rink with sprites of a similar size, so their results still apply.

|  | Mac Plus, SE, Classic | Lisa 2/10 |
| --- | --- | --- |
| Game area | Full screen, 512 x 342 | A window of 512 x 228 under the menu bar |
| Rink | Upright, 252 x 312, scoreboard and crests beside it | Upright, 252 x 208: the same width, and two thirds of the rows, which is the same shape on tall pixels |
| Skater sprite | The current sprites’ poses, redrawn in black and white at this scale | The same pictures with two thirds of the rows |
| Teams told apart by | Solid black against outlined white | The same |
| Target frame rate | 30 frames a second, 60 if tuning allows | 15 to 20 frames a second |
| Skate | Arrow keys or W A S D, held | W A S D or the keypad’s arrows, held |
| Shoot, pass, pass back | Space, X, C | Space, X, C, held |
| Pull goalie, pause, quit | G, P, Q or Escape | G, P or a click, Q or Command-Q |
| Sound | Short beeps for shots, saves, goals, whistles and a goal jingle, each under a tenth of a second where possible | None |

**Art.** The current game is the template, as William asked on 2027-01-01, so the two versions look related. The starting point is Bit Rink’s standard 16-bit look, which William chose on 2027-01-01 after seeing mockups made from both it and the 8-bit look. The rink is the standard look’s 168 x 208 picture drawn at one and a half times its size, which gives 252 x 312. Each picture starts from the current game’s own: the skater and goalie poses, the crests, the title, the pixel lettering, the scoreboard and the menu layout. Each is then reworked by hand into black and white, because a plain conversion of color art turns to mush on a 1-bit screen. Mockups of the main menu and a game screen, set beside the current game, were drawn first and are in the repository under design/mockups. Crests are 32 x 32 on the team picker and 16 x 16 on the scoreboard. Gray areas such as the crowd strip use dot patterns.

**Teams, crests and the box score (mockup `design/mockups/teams-crests-box-score.png`, approved by William on 2027-01-01).**

- **Crests.** Each of Bit Rink's fourteen crests keeps its 16 x 16 drawing and its 7 x 7 mark. A color becomes black, white, a half dot pattern or a light dot pattern by how bright it is, and the outline stays black. Three sizes are drawn from it: 32 x 32 on the menu (each art pixel as 2 x 2), 16 x 16 on the scoreboard, and the mark in the box score at 7 x 7. On a black panel a crest sits on a white plate two pixels wider all round. Crests that read poorly after the conversion (Thunder Hawks, Screwdrivers, Rubber Ducks at least) are redrawn by hand in `art/crests.txt`.
- **Menu.** Two rows above the game and level rows: YOU and CPU, each with the crest, the team's name and arrows. Up and down move between the four rows, left and right change the row, Space plays. The two rows never show the same team: changing one past the other skips it. The choices are remembered while the game runs, and saved with the record.
- **Scoreboard.** The words YOU and CPU become each team's three letters (CAR, WLV), with its 16 x 16 crest to the left of the score.
- **Players.** Unchanged: your team is drawn dark and the other team white.
- **Box score.** A panel over the rink when the game ends: the result (YOU WIN!, CPU WINS, TIE GAME), FINAL, both crests with the score and names, a team table (G, SOG, SV%, FO, FO%), a skater table (G, A, P) with each team's mark, the saved record for that level, and SPACE: PLAY AGAIN, M: MENU. B on the menu shows the last game's box score again.
- **Budget.** A crest and its mark are stored at two bits a pixel, 78 bytes a team and 1.1 KB for all fourteen; the larger sizes are made when drawn. They are in `art/crests.txt`, and ride with the other pictures.

**Lisa controls.** Held keys can be read on the Lisa, as measured on 2027-01-02, so the Lisa plays with the keyboard like the Mac. [The Lisa version](#the-lisa-version) says how. The mouse and the Option keys stay as the way out if that fails on a real Lisa.

**2-on-2 on a Mac Plus.** To keep up, skaters and goalies move two steps at a time, 30 times a second, and the puck
still moves 60 times a second. Scores over thousands of games stay close to Bit Rink’s (tests/README.md).

**Sound on the Mac.** Sound costs about 9 to 13% of the processor while a note plays, so sounds stay short and there is no background music or crowd. M turns it off, and that is remembered.

## Memory, speed and disk budgets

The Lisa’s memory is the tightest limit in the whole plan, and the Mac’s limits are comfortable.

| Budget | Mac Plus, SE, Classic | Lisa 2/10 |
| --- | --- | --- |
| Free memory with the desktop running | A few hundred KB | About 160 KB for a game: its program, its data and everything it asks for. Measured on 2027-01-02 |
| Program size | Up to 60 KB planned; 89 KB as built, which these Macs have room for | Up to 88 KB. The 48 KB first planned came from the size of Nugget’s own Lisa games, and the measurement showed a 112 KB program starts and runs |
| Working memory | Up to 64 KB | Up to 49 KB: a 16 KB block, and up to 33 KB taken at the start, in pieces of 32 KB or less |
| Kept rink picture | 22 KB | 7 KB, and a working copy of the same size |
| Ready-shifted sprites | About 17 KB for 20 pictures | Up to 10 KB, shifted to four places, every other pixel |
| Disk space | Under 100 KB of an 800K floppy | Under 100 KB of the 5 MB hard disk |

**Speed on the Mac.** The speed test measured the share of the processor used at 60 frames a second, in plain C with no hand tuning.

| Skaters on the ice | Average | Worst frame |
| --- | --- | --- |
| 2 (1-on-1, no goalies) | 12% | 20% |
| 8 (3 on 3 with goalies) | 43% | 53% |
| 12 (5 on 5 with goalies) | 65% | 76% |

Bit Rink’s largest game is 2-on-2 with goalies, which is 6 skaters. A real Mac loses some processor time to its screen and to Linux, the real computer players will think harder than the test’s, and sound takes about 10%. The target of 30 frames a second leaves room for all three.

**Speed on the Lisa.** A Lisa-sized version of the speed test was measured on 2027-01-01: 2-on-2 with goalies, a 720 x 364 screen, wider sprites and one screen page. The rules cost about 6,900 processor cycles a step and drawing about 100,700 a frame. Nugget’s notes say a program gets about 70% of the Lisa’s 5 MHz, which is 3.5 million cycles a second. With the rules at 60 steps a second, that leaves room for about 30 frames a second. The real game’s computer players and the desktop will take some of that, so the target is 15 to 20. This was counted in a processor simulator and has not run on a Lisa or a Lisa emulator. Measured on the emulated Lisa on 2027-01-02: a program gets about four fifths of the processor, and the Lisa’s memory is slow, so all told it does about half the work of a Mac Plus. The rules of a 2-on-2 game take about 1.5 million processor cycles a second, about half of what the Lisa has, which leaves the other half for drawing. The target stays 15 to 20 frames a second.

**If the Lisa runs short.** In order: use fewer skating poses, shift sprites while drawing in place of keeping shifted copies, and as a last resort offer only 1-on-1 on the Lisa. The last one would break the same-game rule and is William’s call.

## The Lisa version

Planned on 2027-01-02 with Claude Fable, after William asked for the Lisa version and suggested compression to make it
fit. Nugget Linux for the Lisa was built from its source that day and started on an emulated Lisa 2/10, which is Snow’s
with a few instructions of our own in place of Apple’s ROM. A small test program then measured the machine. Nothing here
has run on a real Lisa: that is [issue 5](https://github.com/Shackelford-Creative/bit-rink-nugget/issues/5).

**What was measured.**

| Question | Answer |
| --- | --- |
| How much memory a game can have | About 160 KB with the desktop idle, for the program, its data and everything it asks for. A 112 KB program started and ran with 48 KB to spare. |
| What happens when memory runs out | Nugget stops the game with a message, and the game gets no warning. With 16 KB left, one more request ended the test program. |
| Whether held keys can be read | Yes. A program can mark keys as held keys in the console’s key table, the way Shift is one, and read eight of them at once. Reading takes 1.7 thousandths of a second. |
| The screen | A window under the menu bar is drawn straight onto the screen. There is one page, and nothing counts the screen’s blanks. Taking the whole screen would cost 32 KB of memory more. |
| Speed | A busy program gets about four fifths of the processor, and memory is slow. All told the Lisa does about half the work of a Mac Plus. Reading the clock costs 2.7 thousandths of a second, and asking the desktop for events 4. |
| The rules’ share | 2-on-2 takes about 1.5 million processor cycles a second for its rules, about half of what the Lisa has. |
| Files | Nugget runs a Lisa app from a copy in memory and uses the copy up as the app starts, so a game can’t read its own file. Other files come through the desktop’s disk helper. |

**Memory: it fits without compression.** Packing a program saves room on the disk, but it has to be unpacked to run, so
it saves no memory. The measurement showed that none is needed: the Lisa has room for the game as it is.

| What | Budget |
| --- | --- |
| The program | Up to 88 KB. The Mac’s is 89 KB with its sound and tunes, which the Lisa leaves out |
| Its data block | 16 KB. Nugget rounds it up to a power of two, and it must stay under 32 KB |
| Taken at the start | Up to 33 KB: the kept rink picture and a working copy of it at 8 KB each, a message 2 KB, the shifted sprites up to 10 KB, the pictures as read up to 5 KB. (28 KB planned at first: the sprites were counted too small) |
| All together | Up to 137 KB |
| Left free while playing | 24 KB or more. The game takes all its memory before the menu shows, and says so and quits if that leaves less than 16 KB |

If a real Lisa has less room than the emulated one, these come in order, and each keeps the game the same: the pictures
packed on the disk and unpacked as they are read, which is where compression helps; the drawing built for size, which
saves 7 KB and costs speed; and the menu and box score as a program of their own, which saves about 10 KB and costs a
few seconds of disk at each change.

**The screen** (mockup `design/mockups/lisa-screens.png`, approved by William on 2027-01-02). The game plays in a window
of 512 x 228 with the game’s name on it, like Nugget’s own Lisa games. A Lisa’s pixels are half again as tall as they are
wide, so everything has two rows where the Mac has three, and the whole screen keeps the Mac’s shape. The rink is
252 x 208. The layout is written once, in the Mac’s rows, and the drawing takes it down to the Lisa’s. The letters have
five rows for the Mac’s seven, and are drawn for that size. (The first mockup brought only the rink to the Lisa’s shape.
William saw that the rest looked squeezed.)

**Art.** The Lisa’s sprites, nets and rink markings are the Mac’s with their rows brought to two thirds. The art script
makes them from the same drawings, and a picture that reads poorly is touched up by hand in the script’s source. They go
in a file of their own, `art/bit-rink-lisa.art`, and the stand-in game’s the same way, so the Lisa carries only its own
pictures.

**Drawing on one page.** What changed is drawn in the working copy of the rink in memory, with the Mac’s drawing code:
the kept rink picture first, then the sprites. Each changed rectangle is then copied to the screen in one go, so nothing
half drawn shows. The panels are drawn straight onto the screen when they change.

**The clock.** The game reads the system clock once a picture. The rules still run 60 steps a second, with the skaters
every second step, exactly as on the Mac.

**Controls.** W A S D or the keypad’s arrows skate, Space shoots, X passes, C asks for a pass back and G pulls the
goalie, all held as on the Mac. While a game is in play and its window is in front, the game marks those keys as held
keys in the console’s key table and reads them together once a picture. It puts the table back when the game is paused,
when another window comes in front, when it quits, and when it is told to stop. P or a click pauses, and Q or
Command-Q quits. The first build step checks that P pauses while a direction is held. If a real Lisa shows a problem
with this, the skater follows the mouse, the button shoots and the Option keys pass.

A game that Nugget stops for memory can’t put the key table back, and those keys would not type until the Lisa is
restarted. That is why the game takes all its memory before it touches the keys.

**Sound.** None: Nugget has none on the Lisa. The menu leaves the sound line out.

**Pictures and the saved record.** Both come through the desktop’s disk helper. The pictures are a file named after
the game with “Art” added, beside the game in the Games folder. The game has it copied to the memory disk, reads it and
deletes the copy. If it isn’t there, the game says which file it looked for and quits. The record is a small file in
the NugPrefs folder, where Nugget’s own apps keep theirs.

**How people get it.** A release carries the two Lisa files, and `tools/lisa/add.py`, which puts them into a Nugget
Linux disk image for the Lisa, for a ProFile emulator or an emulated Lisa. A ready-made disk image would be easier
still, but it contains Nugget Linux itself, so the release would have to carry Nugget’s and Linux’s source with it.
Whether to offer one is William’s to decide when the Lisa version is released.

**The same game.** No rule changes. If the build finds that the Lisa can’t keep the rules of 2-on-2 running at full
speed, it stops and asks William, as for any difference in play.

**As built, on the emulated Lisa, 2027-01-02.** The speed test shows 18.2 pictures a second in 2-on-2 and 31.0 in
1-on-1. 32 KB of memory is free with the game in play, and the program is 85 KB. Steps L1 to L4 are done.
On 2027-01-02 William chose to release it as 0.2.0, labeled as tested only in an emulator.

**Build order.** Built with Claude Opus.

| Step | What gets built | Done when |
| --- | --- | --- |
| L1. The Lisa’s part | `src/plat_lisa.c`: the window, the clock, the one-page drawing and the held keys, with unit tests against a made-up Nugget Linux | 1-on-1 plays on the emulated Lisa with the Mac’s pictures, and its memory and frame rate are measured |
| L2. Art and screens | The Lisa’s pictures from the art script; the rink at 252 x 208; panels, menu and box score in the window | The screens match the approved mockup, for Bit Rink and for the stand-in game |
| L3. Files | The pictures and the record through the disk helper | The record is there after a restart |
| L4. Tests | `tests/lisa.py` plays both games, a shootout and the box score on the emulated Lisa, on GitHub Actions, and checks the memory left | All pass, and the budgets above hold |
| L5. Release | The two files, `tools/lisa/add.py`, the documents, and issue 5 opened for testers | William has the files and the link |


## How people get the game

William set the goal on 2027-01-01: he sends someone a link, they download one floppy image, and the game works with no other steps. The game must run straight off that disk, and be installable if installing leaves room for other apps. He also asked for it to be fully tested on Nugget Linux in an emulator.

**One floppy image.** Each release on the repository’s GitHub page carries `bit-rink.dsk` and `bit-rink.image`, the same 800K Macintosh floppy in the two forms Nugget Linux’s own disks use. It works in a Floppy Emu, on a real floppy and in an emulator. The release page says which Nugget Linux release it was built against and gives the three steps to play.

**Runs off the disk.** With Nugget Linux running, the player puts the disk in, opens its icon, opens its Games folder and opens Bit Rink. Nothing is copied to the hard disk. The saved record is kept on the floppy when it is not locked, and the game plays without saving when it is. On a Mac with one drive, the disk goes in once Nugget Linux is up, as Nugget’s own games disk does.

**One floppy only.** A second disk, which started a Mac straight into the game, was built and tested. William dropped it
on 2027-01-01: it had no sound, because Nugget Linux's single-disk system has none, and it couldn't install the game.

**Nugget Linux's own disks, after that.** William approved this order on 2027-01-01: our own floppy is released
first, and then the game is offered for the games disk that comes with Nugget Linux. Nugget has no store or catalog:
its games are in its own repository, and its author decides. William is asked before anything is sent.

**Installable.** To keep the game, the player drags Bit Rink from the floppy into the Games folder on Nugget HD, and it is in the Apps menu from then on. This is how Nugget Linux installs every app, so no installer is written. The game is one file with its art inside it, about 92 KB on the Mac. That is about 2% of the 5 MB hard disk, and it fills about an eighth of the floppy, so other apps can share the same floppy.

**The Lisa.** Nugget Linux keeps the Lisa’s apps on its ProFile hard disk, and its documents give no way to add an app from a floppy. A release carries the Lisa’s two files, the game and its pictures, and a script that puts them into a Nugget Linux disk image for the Lisa that the player already has. [The Lisa version](#the-lisa-version) has the details.

**Tested on Nugget Linux itself.** Every build step, and every release disk, is run on Nugget Linux in an emulator: the disk is put into a clean Nugget Linux, the game is started from the floppy and played, then dragged to the hard disk and started from there. This is done on the Mac systems and on the Lisa. A disk that has not passed is not released. The Mac Plus tests run on the repository’s own stand-in for a Mac Plus (`tools/plus`), which needs no ROM file.

## Enhancements on stronger hardware

The game starts from the Lisa’s version and adds to it on each stronger machine, while the rules stay the same on all of them. Every enhancement changes only how the game looks, sounds or what extra screens it has, in line with the rule that every look plays the same game.

| Level | Machines | What it adds to the level before |
| --- | --- | --- |
| 1. Base | Lisa 2/10 | The full game: black and white, in a window, 15 to 20 frames a second, no sound |
| 2. Stated Macs | Mac Plus, SE, Classic with 4 MB | Full screen, 30 frames a second, beeps and a goal jingle, more skating poses |
| 3. Faster Macs | SE/30 and other 68030 and 68040 Macs, the PowerPC 601 card | 60 frames a second, a moving crowd, celebrations, longer tunes, and room for playoffs, achievements and the first-person shootout |
| 4. Color | Color 68030 and 68040 Macs, the NeXTstation Color | Team colors with home and away kits, colored crests and ice, larger sprites on the NeXT’s 1120 x 832 screen |

**How the game picks its level.** Each machine family gets its own build from the same source, because Nugget uses a different compiler for each. Inside a build, the game asks the machine what it has: screen size, colors, free memory and sound. It turns on only what fits.

**How the design allows it.** The rules never see the level. The art is kept as sets: a small black and white set, a fuller black and white set, and a color set. Extras such as the crowd, celebrations and music are separate parts that a build can leave out. Adding a level means adding art and a screen part, not touching the rules.

**Order of work.** Levels 1 and 2 are the required systems and come first. Levels 3 and 4 follow as the optional last step. Level 3 is the cheaper of the two, because the SE/30’s screen is the same size and colors as the Plus’s. Level 4 needs new color art and a check of how Nugget’s color desktop lets a game draw, which has not been read in detail yet.

## Testing

The game passes only when it passes on every system in this table. A system that cannot be run counts as a failure, not a skip, as with Bit Rink’s simulator rule.

| Test | Runs on | Shows |
| --- | --- | --- |
| Rule tests, written before each rule | Any modern computer | Each rule does what Bit Rink’s does |
| Hundreds of computer-against-computer games | Any modern computer | Goals, shots and saves per game are close to Bit Rink’s |
| Processor cost per frame | The 68000 simulator used for the speed test | Each frame stays inside its speed budget |
| Mac Plus, two-disk system | The stand-in (tools/plus), on GitHub Actions | Starts from the game’s floppy, plays, quits, within memory and speed |
| Mac Plus, speed | Snow’s Mac Plus with two corrections (tools/snow) | The most realistic frame rate without a real machine |
| Mac Plus, hard disk system | The stand-in, with a disk laid out like Nugget’s | Installs by dragging, and opens with no floppy |
| Mac SE and Mac Classic | Snow’s, with a few instructions of our own in place of the ROM (tools/snow) | Keyboard, mouse, screen and speed on the other two stated Macs |
| Saving on an unlocked floppy | Snow’s Plus, SE and Classic | The record is there the next time |
| Lisa 2/10 | Snow’s Lisa 2/10, with a few instructions of our own in place of the ROM (tools/snow, `MODEL=Lisa`), on GitHub Actions | Starts from the hard disk, plays a full game, with 24 KB or more left free |
| Real machines and drives | Volunteers, one issue for each | What emulators get wrong, mainly speed |

**What is needed first.** The emulator tests need three things that are not in place yet:

- Docker on William’s Mac, and either Nugget’s ready-made build tools image or a build of them that takes a few hours.
- Nugget Linux’s disk images from its Releases page, and a Lisa image built from the nugdesk branch.
- No ROM files: William has none, and Apple’s copyrighted code is never added to the repository. What only a real Mac or Lisa, or an emulator with a ROM, can show stays listed as not tested.

Nugget’s guide warns that emulators mislead on speed. Without a real machine, speed results stay estimates, and the plan keeps spare room for that reason.

## Build order and time

The work runs in seven steps, and William can play the game from step 2 on. The times are guesses for Claude’s working time, not counting William’s rounds of playing and asking for changes.

| Step | What gets built | Done when | Time |
| --- | --- | --- | --- |
| 1. Tools | Docker, Nugget’s build tools, disk images and MAME on William’s Mac; the speed test rebuilt as a real Nugget game | The test rink runs on Nugget Linux in a Mac Plus emulator and its real frame rate is known | 1 to 3 hours, longer if the tools must be built from source |
| 2. Playable 1-on-1 | Rules for skating, the puck, shots, goals and faceoffs; keyboard control; one computer skater; scoreboard | William can play a period of 1-on-1 on the Mac Plus | 3 to 5 hours |
| 3. Lisa check | Done on 2027-01-02 by measuring: see [The Lisa version](#the-lisa-version), which has its own build order | Memory, speed and controls are known | Done |
| 4. Full rules | 2-on-2, teammate, goalies, passing, periods, overtime, shootout, pulling the goalie, three difficulty levels | Rule tests pass and game statistics are close to Bit Rink’s | 5 to 8 hours |
| 5. Teams and screens | Fourteen teams and crests, menu, team picker, pause, intermission, box score, saved record, sound | A full game from menu to box score on both machines | 4 to 6 hours |
| 6. Testing and disks | Every system in the Testing table; a floppy image for the Mac and files for the Lisa’s hard disk; a short read-me | All rows pass and William has the disk images | 2 to 4 hours |
| 7. Later machines (optional) | Enhancement levels 3 and 4: faster Macs, the PowerPC card, then color Macs and the NeXTstation | Only if William asks | Not estimated |

Steps 1 to 6 come to roughly 17 to 30 hours. The Lisa check is placed early on purpose. If the Lisa cannot hold the game, that is known before the full rules are written, and the design can change while it is still cheap.

Step 1 runs on the stand-in, with Nugget Linux built from its source. Step 2’s rules and their tests run on any computer.

## Choices for William

None of these is decided. Each row gives the plan’s working assumption, which stands until William says otherwise. They are in the order they would come up.

| Choice | Why it comes up | Working assumption |
| --- | --- | --- |
| A real machine | William has no ROM files, so tests use a stand-in that needs none. A real Plus or Lisa would give true speed, sound and floppy results. | The stand-in only |
| Whether the Lisa 2/10 is the minimum | Nugget’s release names only the 4 MB Macs. The Lisa is in its app guide and its newer branch. | The Lisa is included. William asked for the Lisa version on 2027-01-02 |
| Sharing the game | Nugget’s app library is under the GNU General Public License version 2, so sharing the game likely means sharing its C source under that license. This is a reading of the license, not legal advice. | `Decided by William on 2027-01-01: open source, in a new repository of its own, apart from the Apple and web code. He hopes for a mention in a video by Nugget Linux's author`. |
| How teams are told apart without color | Black and white cannot show team colors or home and away kits. | One team solid, one outlined |
| Sound | The Mac has one voice and sound slows the game. The Lisa has none. | Short beeps and a goal jingle on the Mac, silence elsewhere |
| Shootout view | The first-person view needs far more drawing than these machines do quickly. | Played from above |
| Lisa controls | Held keys may not be readable in a Lisa window. | Settled on 2027-01-02: they can be read, so it is the keyboard |
| Playoffs and achievements | Each adds screens, art and saved data. | Left out of the first version |
| A smaller game on the Lisa | Only arises if the Lisa cannot keep up with 2-on-2. | Not needed by the measurements; the build stops and asks William if it is |

## Sources

- Nugget Linux [README](https://github.com/ActionRetro/nugget-linux/blob/main/README.md), [app guide](https://github.com/ActionRetro/nugget-linux/blob/main/sdk/README.md), [app library reference](https://github.com/ActionRetro/nugget-linux/blob/main/userland/nugapp/README.md), [porting guide](https://github.com/ActionRetro/nugget-linux/blob/main/PORTING-WITH-AI.md) and [license](https://github.com/ActionRetro/nugget-linux/blob/main/LICENSE), read from a copy of the repository’s main branch on 2027-01-01.
- The [nugdesk branch](https://github.com/ActionRetro/nugget-linux/tree/nugdesk), for the Lisa, SE/30 and NeXT notes.
- Bit Rink’s `README.md`, `LOOKS.md` and engine files in the Bit Rink repository at commit `86d334d`.
- The speed test of 2027-01-01, kept in this repository under `tools/speedtest/`.
