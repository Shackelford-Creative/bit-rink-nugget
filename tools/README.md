# Tools

None of these is needed to change the rules, the drawing or the menu: `tests/run.sh` is enough for that.

| Folder | What it does | Needs |
| --- | --- | --- |
| [sim](sim/README.md) | Runs the game alone on a simulated 68000 and measures it | Musashi, a 68000 compiler |
| [plus](plus/README.md) | A small Macintosh Plus that starts Nugget Linux without Apple's ROM | Musashi |
| [snow](snow/README.md) | The same with Snow's Macintosh Plus, for realistic speed | Rust |
| [nugget](nugget/README.md) | Builds Nugget Linux from source, and the game and its floppy | Docker |
| [onedisk](onedisk/README.md) | One disk that starts straight into the game | Docker, genromfs, zopfli |
| [art](art/README.md) | Draws the players' pictures | Python |
| [speedtest](speedtest/README.md) | The first test of whether this could work at all. Kept as a record | Musashi |
