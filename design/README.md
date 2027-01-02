# Design

These are pictures of Bit Rink's art, **copyright Shackelford Creative, LLC**, and not under the GPL: [NAME-AND-LOOK.md](../NAME-AND-LOOK.md).

`mockups/` holds pictures only. No game code draws them yet.

| File | What it shows |
| --- | --- |
| `mockups-beside-current-game.png` | The main menu and a 2-on-2 game on a Mac Plus, made from Bit Rink's standard look. **This is the look the owner chose to build from (2027-01-01).** |
| `mac-plus-menu.png`, `mac-plus-game.png` | Those two screens alone, at 512 x 342 |
| `teams-crests-box-score.png` | The fourteen crests, the menu's team rows, the scoreboard with crests and the box score. **Approved by the owner (2027-01-01).** |
| `lisa-screens.png` | The menu and a 2-on-2 game in a window on Nugget's Lisa desktop, as tall as a Lisa shows them: the Mac's screens with the rink's rows brought to two thirds. Shown to the owner on 2027-01-02, waiting for approval. Made by `tools/lisa-mock.py` from screenshots of the Mac version and of Nugget's Lisa desktop |
| `mockups-from-8-bit-look.png`, `mac-plus-menu-8bit.png`, `mac-plus-game-8bit.png` | The same screens made from Bit Rink's 8-bit look, kept for comparison |

The skaters are an automatic conversion of the current art. The real art is cleaned up by hand.

`tools/` holds the scripts that made them (`conv.py`, `compose.py`, `compose8.py`, and `crests.py` with `screens.py` for the teams). They read screenshots
and the pixel font from the Bit Rink apps repository, which is private, and the paths inside them are the
ones used on the day. They are kept as a record of the method, not as a build step.
