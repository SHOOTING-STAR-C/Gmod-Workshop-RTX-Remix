"""Upload a content pack with gmpublish: create a new hidden item, or update one (SKILL.md steps 9 and "Updating an
item", ADR 0657). Runs the gmpublish.exe that the main checkout's out/workshop/local.json names, from its game root,
through publish_workshop.run_gmpublish: when the only failure is Steam's stale ActiveProcess pid (pitfall 13), it
retries with the reviewed publisher copy the RTX item uses (ADR 0058). Nothing of Steam's is written: no registry
value, no file. See pack_publish.py.md.
"""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(REPO / "tools"))

import publish_workshop as pw  # noqa: E402

ITEM_ID = re.compile(r"Your new item ID is (\d+)")
FALLBACK_LINE = "retrying the reviewed publisher copy"
CHANGES_LIMIT = 8000


def gmpublish_path() -> Path:
    """The reviewed gmpublish.exe: tools/workshop.json's, replaced by the main checkout's out/workshop/local.json."""
    return Path(pw.load_config(pw.CONFIG, pw.STATE / pw.LOCAL_CONFIG)["gmpublish"])


def arguments(args: argparse.Namespace) -> list[str]:
    if args.action == "create":
        return ["create", "-addon", str(args.gma.resolve()), "-icon", str(args.icon.resolve())]
    found = ["update", "-id", args.id, "-addon", str(args.gma.resolve())]
    if args.icon:
        found += ["-icon", str(args.icon.resolve())]
    return found + ["-changes", args.changes]


def refusal(args: argparse.Namespace) -> str | None:
    """Why the command line cannot be run, or None."""
    for name in ("gma", "icon"):
        path = getattr(args, name, None)
        if path is not None and not path.is_file():
            return f"--{name}: no such file: {path}"
    if args.action == "update":
        if not args.id.isdigit():
            return "--id must be a Workshop item id"
        if '"' in args.changes or not args.changes.isascii() or len(args.changes) > CHANGES_LIMIT:
            return f"--changes must be ASCII without double quotes, at most {CHANGES_LIMIT} characters"
    return None


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    actions = parser.add_subparsers(dest="action", required=True)
    create = actions.add_parser("create", help="a new item, hidden")
    create.add_argument("--gma", type=Path, required=True)
    create.add_argument("--icon", type=Path, required=True, help="512x512 baseline JPEG under 1 MB")
    create.add_argument("--log", type=Path, required=True, help="gmpublish's whole output (the record of the id)")
    update = actions.add_parser("update", help="a new archive for an item")
    update.add_argument("--id", required=True)
    update.add_argument("--gma", type=Path, required=True)
    update.add_argument("--icon", type=Path)
    update.add_argument("--changes", required=True, help="the change note: ASCII, no double quotes")
    update.add_argument("--log", type=Path, required=True)
    args = parser.parse_args(argv)

    problem = refusal(args)
    if problem:
        print(f"pack_publish: {problem}", file=sys.stderr)
        return 2
    try:
        tool = gmpublish_path()
    except pw.PublishError as error:
        print(f"pack_publish: {error}", file=sys.stderr)
        return 2
    if not tool.is_file():
        print(f"pack_publish: gmpublish not found: {tool}", file=sys.stderr)
        return 2
    if not pw.steam_running():
        print("pack_publish: Steam is not running: start it (signed in to the item's owner), then run this again")
        return 1

    lines: list[str] = []
    try:
        code, output = pw.run_gmpublish(tool, arguments(args), lines.append)
    except pw.PublishError as error:  # the fallback refused: an unreviewed build, or Steam's API did not start
        lines.append(f"refused: {error}")
        code, output = None, ""
    args.log.parent.mkdir(parents=True, exist_ok=True)
    args.log.write_text("\n".join(lines) + "\n--- gmpublish output ---\n" + output + "\n", encoding="utf-8")

    if any(FALLBACK_LINE in line for line in lines):
        print("pack_publish: Steam's ActiveProcess pid was stale; the reviewed publisher copy was used (nothing written)")
    if code is None:
        print(f"pack_publish: {lines[-1]}; nothing uploaded, see {args.log}")
        return 1
    if code or "Success!" not in output:
        print(f"pack_publish: gmpublish failed (exit {code}); see {args.log}")
        return 1
    if args.action == "create":
        found = ITEM_ID.search(output)
        print(f"pack_publish: created item {found.group(1) if found else '(id not found in the output)'}")
        print("pack_publish: " + ("marked as hidden" if "marked as hidden" in output else "visibility not reported"))
    else:
        print(f"pack_publish: updated item {args.id}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
