# 0722 Changed files are tried over the deployed package

Status: proposed 2026-12-30.

## Why

To see a changed Lua file in the game, a whole package was built, installed and deployed: 3.8 GB for a few kilobytes, several times a day and for
each topic. A file copied by hand does not stay: at the next start the loader finds that it differs from the package and puts the packaged one back.

## Decision

`tools/steam/overlay.py` puts files over the deployed ones of a test copy. It writes their hash, size and time into the loader's journal and sets
the journal's hold to the deployed packages, which is what a rollback leaves behind. The loader then deploys nothing and starts what the journal has.

- The loader is not changed, and no player's install has a new way in: the tool only runs on test copies.
- What was there is kept, and `--undo` restores bytes, times, journal entries and hold.
- Any other set of packages ends the hold, so a real package always wins.
- After placing, the loader itself is asked (`nlctl apply --dry-run`). A copy that would deploy again is put back at once.

## What else was considered

- **A development folder as a package** (`allow.dev_folders`): needs the whole package unpacked and a manifest with every hash.
- **A package with only the changed files:** two packages may not place the same file.
- **Turning the check off in `config.json`:** a change of the loader, for a need only developers have.
