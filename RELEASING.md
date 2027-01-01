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
3. Tag that commit on `main` `v` and the version, such as `v0.1.0`, and make a GitHub release from the tag with the
   changelog's text and the floppy images. Mark it as a pre-release if the version has a `-` in it.

A released version is never changed. A mistake in one is fixed in the next.
