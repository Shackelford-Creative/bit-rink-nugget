# Versions and releases

Versions follow [SemVer 2.0.0](https://semver.org): MAJOR.MINOR.PATCH.

| Number | Goes up when | For example |
| --- | --- | --- |
| MAJOR | Something that worked for a player stops working | A machine or a Nugget Linux release is no longer supported, or an older saved record can't be read |
| MINOR | Something is added and everything that worked still does | A new game type, screen or machine |
| PATCH | Something is fixed, and nothing is added | A rule that didn't match Bit Rink, a drawing mistake, a faster frame |

The higher number that applies wins, and the ones after it go back to 0.

While the first number is 0 the game is still being built, and a MINOR version may change anything. 1.0.0 is the
version with everything in [PLAN.md](PLAN.md)'s first version. A version for trying out ends in `-beta.1`,
`-beta.2` and so on.

These numbers are this repository's own. The web and App Store versions of Bit Rink have theirs.

## Where the version is

- `src/version.h` is the one place the game reads it from. The menu, the speed test and the About box show it.
- `CHANGELOG.md` has a heading for each version. `tests/version.sh`, part of `tests/run.sh`, fails if the newest
  one isn't the same as `src/version.h`.
- A change players would notice adds its line to the changelog in the same pull request. The first one after a
  release also raises the version, and a later one raises it further if it has to.

## Making a release

1. Put the date in the changelog's newest heading: `## 0.1.0 (2027-01-31)`.
2. Merge that by pull request, with the "Tests" and "Nugget Linux" checks passing.
3. Check the first thing under "Before any release" below.
4. On GitHub, open **Actions**, then **Release**, and press **Run workflow** on `main`. It takes the floppies that
   the "Nugget Linux" check built and played from that commit, packs their source, and drafts a release with both and
   the changelog's text. It stops if a check hasn't passed or the changelog has no date.
5. Read the draft under **Releases** and press **Publish**. That also makes the tag, such as `v0.1.0`.

A released version is never changed. A mistake in one is fixed in the next.

## Before any release

**The art is out of the program.** The pictures are not under the GPL ([NAME-AND-LOOK.md](NAME-AND-LOOK.md)), and
Nugget Linux's app library, which every build of the game contains, is. A program with both compiled in can't be
shared on both sets of terms. So the pictures are a file of their own that the program reads
(`art/bit-rink.art`). Check that nothing since has compiled one in.

**Every disk points to its source.** The GPL asks that whoever gets a program can get the source it was built
from. The release's text carries a source note:

| Disk | What is on it | The source note names |
| --- | --- | --- |
| The plain floppy | The game, built with Nugget Linux's app library and uClibc-ng | This repository at the release's tag, and the Nugget Linux commit it was built with (`tools/nugget/build.sh` has it) |
| The one-disk version | The same, with Linux, BusyBox and Nugget Linux's desktop | All of that, and a source archive attached to the release: the kernel, BusyBox and uClibc-ng as built, with Nugget Linux's changes and ours (`tools/onedisk`) |

A link to someone else's repository is not enough for the one-disk version, because that repository can change or
go away. The archive is attached to our release. `tools/nugget/sources.sh` makes it, for both disks, from the versions in
`tools/nugget/pins.sh` that the disks are built from, and `tools/release-notes.sh` writes the note.
