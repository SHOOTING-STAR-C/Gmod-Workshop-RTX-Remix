# pack_publish.py

Uploads a content pack to the Steam Workshop with `gmpublish`: `create` makes a new item, which Steam marks hidden;
`update` gives an item a new archive. It is SKILL.md's step 9 and step 4 of "Updating an item".

The user, 2026-12-29: "Update the procedure, don't rely on a registry value. If I restart I have to set it everytime."
`gmpublish` refuses with "Couldn't initialize Steam!" while Steam runs whenever
`HKCU\Software\Valve\Steam\ActiveProcess\pid` names a process that is gone ([pitfall 13](../references/pitfalls.md)),
which this Steam client never refreshes. Uploads no longer depend on that value
([ADR 0657](../../../docs/decisions/0657-content-packs-upload-through-the-reviewed-publisher-and-test-on-the-default-branch.md)).
The script runs the upload through `publish_workshop.run_gmpublish`, the code that uploads the RTX item. When the only
failure is that early check, it makes the reviewed publisher copy of
[ADR 0058](../../../docs/decisions/0058-gmpublish-preflight-fallback-recorded.md) in `out\tmp` and runs that once. The
copy is checked first: it must be the reviewed `gmpublish.exe` (SHA-256), with the expected bytes at the check, beside
the reviewed `steam_api64.dll`, and Steam's API must start. Only that check is skipped. Steam's sign-in, ownership and
upload stay Steam's. Nothing of Steam's is written, neither a registry value nor a file.

## Usage

```powershell
python -E -s skills\workshop-content-pack\scripts\pack_publish.py create --gma "$B\<n>-rtx.gma" --icon "$B\icon.jpg" --log "$B\gmpublish-create.log"
python -E -s skills\workshop-content-pack\scripts\pack_publish.py update --id <id> --gma "$B\<n>-rtx.gma" [--icon "$B\icon.jpg"] --changes "<version>: <what changed>" --log "$B\gmpublish-update.log"
```

`-E -s`, not `-I`: the script imports `tools\publish_workshop.py` from its own checkout.

| Option | Meaning |
|---|---|
| `create` / `update` | a new item (hidden), or a new archive for the item `--id` |
| `--gma` | the pack's archive |
| `--icon` | `create`: required, a 512x512 baseline JPEG under 1 MB (the only kind `gmpublish` takes); `update`: optional, replaces the icon |
| `--changes` | `update`: the change note, ASCII without straight double quotes, at most 8000 characters |
| `--log` | where `gmpublish`'s whole output goes: the record of the item id. Its first lines carry the account's Steam ID: keep it in the build folder, never quote those lines |

## Inputs and outputs

- Reads `tools\workshop.json` and the main checkout's git-ignored `out\workshop\local.json` for the `gmpublish.exe`
  path (the x86-64 copy's reviewed build), as `publish_workshop.py` does.
- Runs `gmpublish.exe` from its game root (which holds `steam_appid.txt`). With Steam running and signed in to the
  item's owner, it uploads the archive. `create` takes the archive's title as the item's title, and `update` never
  changes the title. Both set the item's tags from the archive's `addon.json`
  ([pitfall 40](../references/pitfalls.md)).
- Writes `--log`. The fallback's copy lives in a temporary folder under the checkout's `out\tmp`, removed after use.
- Prints only its own result lines: the new item's id, whether Steam marked it hidden, and whether the reviewed copy was
  needed. None of them holds an account id.

## Side effects

It uploads to the Workshop. That is outward-facing, so it runs only for a pack the user asked to upload (SKILL.md,
"Rules"). It never writes Steam's registry, settings or files. Unlike the hooks, it does not check that Steam runs
the account that owns the item: `gmpublish` reports that itself.

## Exit codes

- 0: `gmpublish` reported success.
- 1: Steam is not running, the fallback refused (an unreviewed `gmpublish.exe` or `steam_api64.dll`, or Steam's API
  did not start), or `gmpublish` failed. The log holds its output. Tell the user, and never write Steam's registry to
  get past it.
- 2: a bad command line, a missing file, or no `gmpublish.exe`.

Tests: [test_pack_publish.py](../../../tools/tests/test_pack_publish.py.md). Written by Claude for this user; not
third-party code.
