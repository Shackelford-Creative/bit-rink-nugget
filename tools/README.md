# Tools

None of these is needed to change the rules, the drawing or the menu: `tests/run.sh` is enough for that.

| Folder | What it does | Needs |
| --- | --- | --- |
| [sim](sim/README.md) | Runs the game alone on a simulated 68000 and measures it | Musashi, a 68000 compiler |
| [plus](plus/README.md) | A small Macintosh Plus that starts Nugget Linux without Apple's ROM | Musashi |
| [snow](snow/README.md) | The same with Snow's Macintosh Plus, for realistic speed | Rust |
| [nugget](nugget/README.md) | Builds Nugget Linux from source, and the game and its floppy | Docker |
| [onedisk](onedisk/README.md) | One disk that starts straight into the game | Docker, genromfs, zopfli |
| [art](art/README.md) | The letters, and Nugget Hockey's free pictures (Bit Rink's are in [../art](../art/README.md)) | Python |
| `game.sh` | Says what the game is called, for the other scripts ([../FORKING.md](../FORKING.md)) | |
| `release-notes.sh` | Writes a release's text ([../RELEASING.md](../RELEASING.md)) | |
| [speedtest](speedtest/README.md) | The first test of whether this could work at all. Kept as a record | Musashi |
