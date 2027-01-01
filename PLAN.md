# Bit Rink for Nugget Linux: plan and design

Written 2027-01-01 with Claude Fable for William Shackelford. This file is the design the build follows.

## Where it stands

2027-01-01. The Macintosh version is built: both games, the shootout, pulling the goalie, the teams, the box score
and the saved record. It plays from the menu to the box score on Nugget Linux, from a floppy on an emulated Plus, SE
and Classic, and from a hard disk on an emulated Plus. 1-on-1 is over the goal of 30 frames a second; 2-on-2 is just
under it, at 27 to 30 ([tools/snow](tools/snow/README.md) has the numbers). Of the steps below, 1, 2 and 4 are done,
and so is the Mac's part of 5 and 6. The Lisa check, step 3, was passed over to get the Mac version onto a floppy
first, and the Lisa follows version 0.1.0. Nothing has run on a real machine: that is
[issue 9](https://github.com/Shackelford-Creative/bit-rink-nugget/issues/9).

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
| Memory | 4 MB, a few hundred KB free with the desktop running | 2 MB, about 120 KB free |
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

**How those terms are written (Fable's review, approved by William on 2027-01-01).** The code is GPL version 2 only. The art (players, crests, title) is copyright Shackelford Creative, LLC, on its own terms. The name is a trademark, which is what protects a name. The design of the screens is not reserved, because the code that draws them is GPL. Three build steps follow from this, and the first two come before any release: (1) the pictures move out of the program into data it reads at the start, attached to the end of the game's file (built 2027-01-01; opens from a floppy, a hard disk and the Apps menu); (2) each release carries a source note, and the one-disk version a source archive; (3) every source file starts with its license line. A lawyer should read NAME-AND-LOOK.md before the first release.

**Nugget Hockey, the stand-in (William, 2027-01-01).** Forking has to be easy, and the copyrighted art stays in its own files. So Bit Rink’s name and art are all in `art/`, and without that folder the same game builds as Nugget Hockey, with a name, teams and plain pictures that are all open source. [FORKING.md](FORKING.md) has the steps.

## Screen, art, controls and sound

The game’s screens follow the current Bit Rink, as William decided on 2027-01-01: the same screens in the same order, and the same upright rink with a net at the top and bottom. Bit Rink’s rink is 84 by 104 units and is drawn today at 168 x 208 pixels. The port draws it at three times the units, 252 x 312, which fits both screens whole, so nothing scrolls. The scoreboard, crests and key hints sit beside the rink, much like the iPad’s sideways layout. The speed tests used a sideways rink with sprites of a similar size, so their results still apply.

|  | Mac Plus, SE, Classic | Lisa 2/10 |
| --- | --- | --- |
| Game area | Full screen, 512 x 342 | A window of about 700 x 330 under the menu bar |
| Rink | Upright, 252 x 312, scoreboard and crests beside it | Upright, about 378 x 312 to look the same shape on tall pixels, scoreboard and crests beside it |
| Skater sprite | The current sprites’ poses, redrawn in black and white at this scale | The same, drawn wider to look right on tall pixels |
| Teams told apart by | Solid black against outlined white | The same |
| Target frame rate | 30 frames a second, 60 if tuning allows | 15 to 20 frames a second |
| Skate | Arrow keys or W A S D, held | To be settled in the first Lisa step, see below |
| Shoot, pass, pass back | Space, X, C | Mouse button and the two Option keys, or keys if held keys work |
| Pull goalie, pause, quit | G, P, Q or Escape | G, P or Escape, Command-Q |
| Sound | Short beeps for shots, saves, goals, whistles and a goal jingle, each under a tenth of a second where possible | None |

**Art.** The current game is the template, as William asked on 2027-01-01, so the two versions look related. The starting point is Bit Rink’s standard 16-bit look, which William chose on 2027-01-01 after seeing mockups made from both it and the 8-bit look. The rink is the standard look’s 168 x 208 picture drawn at one and a half times its size, which gives 252 x 312. Each picture starts from the current game’s own: the skater and goalie poses, the crests, the title, the pixel lettering, the scoreboard and the menu layout. Each is then reworked by hand into black and white, because a plain conversion of color art turns to mush on a 1-bit screen. Mockups of the main menu and a game screen, set beside the current game, were drawn first and are in the repository under design/mockups. Crests are 32 x 32 on the team picker and 16 x 16 on the scoreboard. Gray areas such as the crowd strip use dot patterns.

**Teams, crests and the box score (mockup `design/mockups/teams-crests-box-score.png`, approved by William on 2027-01-01).**

- **Crests.** Each of Bit Rink's fourteen crests keeps its 16 x 16 drawing and its 7 x 7 mark. A color becomes black, white, a half dot pattern or a light dot pattern by how bright it is, and the outline stays black. Three sizes are drawn from it: 32 x 32 on the menu (each art pixel as 2 x 2), 16 x 16 on the scoreboard, and the mark in the box score at 7 x 7. On a black panel a crest sits on a white plate two pixels wider all round. Crests that read poorly after the conversion (Thunder Hawks, Screwdrivers, Rubber Ducks at least) are redrawn by hand in `art/crests.txt`.
- **Menu.** Two rows above the game and level rows: YOU and CPU, each with the crest, the team's name and arrows. Up and down move between the four rows, left and right change the row, Space plays. The two rows never show the same team: changing one past the other skips it. The choices are remembered while the game runs, and saved with the record.
- **Scoreboard.** The words YOU and CPU become each team's three letters (CAR, WLV), with its 16 x 16 crest to the left of the score.
- **Players.** Unchanged: your team is drawn dark and the other team white.
- **Box score.** A panel over the rink when the game ends: the result (YOU WIN!, CPU WINS, TIE GAME), FINAL, both crests with the score and names, a team table (G, SOG, SV%, FO, FO%), a skater table (G, A, P) with each team's mark, the saved record for that level, and SPACE: PLAY AGAIN, M: MENU. B on the menu shows the last game's box score again.
- **Budget.** A crest and its mark are stored at two bits a pixel, 78 bytes a team and 1.1 KB for all fourteen; the larger sizes are made when drawn. They are in `art/crests.txt`, and ride with the other pictures.

**Lisa controls.** On the Mac a full-screen game reads which keys are held. On the Lisa a game runs in a window, and Nugget’s guide only promises typed keys, the mouse and the held Option keys there. The first Lisa step checks whether held keys can be read. If they cannot, the skater follows the mouse pointer, the button shoots and the Option keys pass, which is how Nugget’s own Lisa games are played.

**2-on-2 on a Mac Plus.** To keep up, skaters and goalies move two steps at a time, 30 times a second, and the puck
still moves 60 times a second. Scores over thousands of games stay close to Bit Rink’s (tests/README.md).

**Sound on the Mac.** Sound costs about 9 to 13% of the processor while a note plays, so sounds stay short and there is no background music or crowd. M turns it off, and that is remembered.

## Memory, speed and disk budgets

The Lisa’s memory is the tightest limit in the whole plan, and the Mac’s limits are comfortable.

| Budget | Mac Plus, SE, Classic | Lisa 2/10 |
| --- | --- | --- |
| Free memory with the desktop running | A few hundred KB | 112 to 160 KB in Nugget’s notes, with a largest single piece of 60 to 116 KB |
| Program size | Up to 60 KB planned; 89 KB as built, which these Macs have room for | Up to 48 KB. The Mac’s 89 KB has to shrink by nearly half before it fits, because the Lisa runs apps from a copy held in memory. Nugget’s own Lisa games are about 15 to 45 KB. |
| Working memory | Up to 64 KB | Up to 56 KB, in blocks of 32 KB or less |
| Kept rink picture | 22 KB | 27 KB |
| Ready-shifted sprites | About 17 KB for 20 pictures | About 12 KB for 10 pictures, with fewer skating poses |
| Disk space | Under 100 KB of an 800K floppy | Under 100 KB of the 5 MB hard disk |

**Speed on the Mac.** The speed test measured the share of the processor used at 60 frames a second, in plain C with no hand tuning.

| Skaters on the ice | Average | Worst frame |
| --- | --- | --- |
| 2 (1-on-1, no goalies) | 12% | 20% |
| 8 (3 on 3 with goalies) | 43% | 53% |
| 12 (5 on 5 with goalies) | 65% | 76% |

Bit Rink’s largest game is 2-on-2 with goalies, which is 6 skaters. A real Mac loses some processor time to its screen and to Linux, the real computer players will think harder than the test’s, and sound takes about 10%. The target of 30 frames a second leaves room for all three.

**Speed on the Lisa.** A Lisa-sized version of the speed test was measured on 2027-01-01: 2-on-2 with goalies, a 720 x 364 screen, wider sprites and one screen page. The rules cost about 6,900 processor cycles a step and drawing about 100,700 a frame. Nugget’s notes say a program gets about 70% of the Lisa’s 5 MHz, which is 3.5 million cycles a second. With the rules at 60 steps a second, that leaves room for about 30 frames a second. The real game’s computer players and the desktop will take some of that, so the target is 15 to 20. This was counted in a processor simulator and has not run on a Lisa or a Lisa emulator.

**If the Lisa runs short.** In order: use fewer skating poses, shift sprites while drawing in place of keeping shifted copies, and as a last resort offer only 1-on-1 on the Lisa. The last one would break the same-game rule and is William’s call.

## How people get the game

William set the goal on 2027-01-01: he sends someone a link, they download one floppy image, and the game works with no other steps. The game must run straight off that disk, and be installable if installing leaves room for other apps. He also asked for it to be fully tested on Nugget Linux in an emulator.

**One floppy image.** Each release on the repository’s GitHub page carries `bit-rink.dsk` and `bit-rink.image`, the same 800K Macintosh floppy in the two forms Nugget Linux’s own disks use. It works in a Floppy Emu, on a real floppy and in an emulator. The release page says which Nugget Linux release it was built against and gives the three steps to play.

**Runs off the disk.** With Nugget Linux running, the player puts the disk in, opens its icon, opens its Games folder and opens Bit Rink. Nothing is copied to the hard disk. The saved record is kept on the floppy when it is not locked, and the game plays without saving when it is. On a Mac with one drive, the disk goes in once Nugget Linux is up, as Nugget’s own games disk does.

**Or one disk that starts the game.** Approved by William on 2027-01-01, beside the plain floppy and not in place of
it: an 800K disk a Mac starts from, which goes straight into Bit Rink. It is Nugget Linux’s single-disk system
with the game inside and the shell tools it doesn’t need left out, because that disk is full as it comes. Nugget’s
documents ask that a changed version has its own name, so the disk is called Bit Rink, “on Nugget Linux”. This is
for playing at once on a Mac with nothing else set up. It can’t install to a hard disk; the plain floppy does that.

**Nugget Linux's own disks, after that.** William approved this order on 2027-01-01: our own floppy is released
first, and then the game is offered for the games disk that comes with Nugget Linux. Nugget has no store or catalog:
its games are in its own repository, and its author decides. William is asked before anything is sent.

**Installable.** To keep the game, the player drags Bit Rink from the floppy into the Games folder on Nugget HD, and it is in the Apps menu from then on. This is how Nugget Linux installs every app, so no installer is written. The game is one file with its art inside it, about 92 KB on the Mac. That is about 2% of the 5 MB hard disk, and it fills about an eighth of the floppy, so other apps can share the same floppy.

**The Lisa.** Nugget Linux keeps the Lisa’s apps on its ProFile hard disk, and its documents give no way to add an app from a floppy. Until a way is found, the Lisa gets the game as a copy of Nugget’s Lisa disk image with Bit Rink added, built by a script in the repository. How the Lisa takes an added app is checked in build step 3.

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
| Mac Plus, the one-disk version | The stand-in, by the disk’s own loader | Goes from starting the Mac into the game, plays, quits |
| Mac Plus, hard disk system | The stand-in, with a disk laid out like Nugget’s | Installs by dragging, and opens with no floppy |
| Mac SE and Mac Classic | Snow’s, with a few instructions of our own in place of the ROM (tools/snow) | Keyboard, mouse, screen and speed on the other two stated Macs |
| Saving on an unlocked floppy | Snow’s Plus, SE and Classic | The record is there the next time |
| Lisa 2/10 | LisaEm with Nugget’s patch | Starts from the hard disk, plays a full game, within 120 KB |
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
| 3. Lisa check | The same game in a Lisa window; memory and speed measured; controls settled | 1-on-1 plays on the Lisa inside its budgets, or the shortfall is known | 2 to 4 hours |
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
| Whether the Lisa 2/10 is the minimum | Nugget’s release names only the 4 MB Macs. The Lisa is in its app guide and its newer branch. | The Lisa is included |
| Sharing the game | Nugget’s app library is under the GNU General Public License version 2, so sharing the game likely means sharing its C source under that license. This is a reading of the license, not legal advice. | `Decided by William on 2027-01-01: open source, in a new repository of its own, apart from the Apple and web code. He hopes for a mention in a video by Nugget Linux's author`. |
| How teams are told apart without color | Black and white cannot show team colors or home and away kits. | One team solid, one outlined |
| Sound | The Mac has one voice and sound slows the game. The Lisa has none. | Short beeps and a goal jingle on the Mac, silence elsewhere |
| Shootout view | The first-person view needs far more drawing than these machines do quickly. | Played from above |
| Lisa controls | Held keys may not be readable in a Lisa window. | Keys if they work, otherwise the mouse and Option keys |
| Playoffs and achievements | Each adds screens, art and saved data. | Left out of the first version |
| A smaller game on the Lisa | Only arises if step 3 shows the Lisa cannot hold 2-on-2. | Not needed unless step 3 says so |

## Sources

- Nugget Linux [README](https://github.com/ActionRetro/nugget-linux/blob/main/README.md), [app guide](https://github.com/ActionRetro/nugget-linux/blob/main/sdk/README.md), [app library reference](https://github.com/ActionRetro/nugget-linux/blob/main/userland/nugapp/README.md), [porting guide](https://github.com/ActionRetro/nugget-linux/blob/main/PORTING-WITH-AI.md) and [license](https://github.com/ActionRetro/nugget-linux/blob/main/LICENSE), read from a copy of the repository’s main branch on 2027-01-01.
- The [nugdesk branch](https://github.com/ActionRetro/nugget-linux/tree/nugdesk), for the Lisa, SE/30 and NeXT notes.
- Bit Rink’s `README.md`, `LOOKS.md` and engine files in the Bit Rink repository at commit `86d334d`.
- The speed test of 2027-01-01, kept in this repository under `tools/speedtest/`.
