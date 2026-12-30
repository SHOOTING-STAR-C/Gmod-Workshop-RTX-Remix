# test_pack_publish.py

Unit tests for [pack_publish.py](../../skills/workshop-content-pack/scripts/pack_publish.py.md), the content packs'
upload ([ADR 0657](../../docs/decisions/0657-content-packs-upload-through-the-reviewed-publisher-and-test-on-the-default-branch.md)).

`gmpublish` and Steam are never started. `subprocess.run` is replaced. The reviewed publisher bytes and the Steam API
are synthetic, as in [test_publish_workshop.py](test_publish_workshop.py.md)'s preflight tests, and the run's scratch
folder lies under `out\tmp`.

| Test | Proves |
|---|---|
| `test_create_passes_a_stale_pid_with_the_reviewed_copy_and_writes_nothing_of_steams` | `create` hits the stale-pid error, then retries once with the reviewed copy in `out\tmp` with the same arguments. It prints the new item's id and that it is hidden, and writes the log. The original `gmpublish.exe` and `steam_api64.dll` stay byte-identical |
| `test_update_passes_id_archive_icon_and_note_in_order` | `update` passes `-id`, `-addon`, `-icon` and `-changes` in that order; a plain success needs no probe of Steam's API |
| `test_a_refused_fallback_uploads_nothing_and_fails` | when Steam's API does not start, the copy is refused: one `gmpublish` run, exit 1, `refused` in the log |
| `test_a_failed_upload_is_not_reported_as_success` | an exit code other than 0 is reported as a failure (exit 1) |
| `test_bad_command_lines_and_a_closed_steam_run_no_gmpublish` | a note with a double quote, an item id that is not a number and a missing archive exit 2, and a closed Steam exits 1. `gmpublish` is not started in any of these cases |

## Usage

```powershell
python -E -s -m unittest tools.tests.test_pack_publish   # or: tools\test.ps1 -SkipNative
```

No side effects outside its own folder under `out\tmp`, which it removes. Exit code: unittest's (0 when every test
passes).
