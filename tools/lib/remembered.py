"""Passes remembered by content: what a check read, signed so that a change of any of it shows, kept in one file that
every worktree of a clone shares. tools/check.py uses it; see remembered.py.md.

Checkout   the files of a working tree by content (git's blob ids, also for changed and new files)
Reach      what a program that tells us nothing may have read, from its command line and its scripts
Memory     the passes (SQLite)
"""
from __future__ import annotations

import ast
import bisect
import hashlib
import importlib.util
import json
import os
import re
import shutil
import site
import sqlite3
import subprocess
import sys
import time
import zlib
from pathlib import Path

FORMAT = 2               # raise it when what is traced or signed changes: older passes then count no more
KEPT = 12                # passes kept for each check: branches with different contents take turns
SCRIPTS = {'.ps1', '.psm1', '.py', '.bat', '.cmd', '.sh', '.lua', '.js', '.cjs', '.mjs'}
SCAN_LIMIT = 1 << 20
SCANS = re.compile(r'\b(?:rglob|glob|walk|iterdir|scandir|listdir|Get-ChildItem)\b')
WORD = re.compile(r'[^\s"\'`<>|*?,;=(){}\[\]$]+')
IMPORT = re.compile(r'^[ \t]*(?:from[ \t]+([\w.]+)[ \t]+import|import[ \t]+([\w., \t]+))', re.M)
# git commands whose answer does not depend on what the repository holds.
HARMLESS_GIT = {'--git-common-dir', '--show-toplevel', '--git-dir', '--git-path', '--version', 'config', 'init', 'hash-object'}
PYTHON_FOLDERS = ('tools', 'tools/ci', 'tools/lib', 'tools/tests')
TELLS = {'luajit', 'cl', 'link', 'lib', 'ml64', 'rc'}   # suite_trace.lua and /sourceDependencies say what these read


def run_git(root, *args, text_in=None) -> bytes:
    done = subprocess.run(['git', *args], cwd=root, input=text_in, capture_output=True)
    if done.returncode:
        raise RuntimeError('git %s: %s' % (' '.join(args[:2]), done.stderr.decode('utf-8', 'replace').strip()))
    return done.stdout


def main_checkout(root) -> Path:
    """The working tree that holds the clone's .git folder, from any of its worktrees."""
    common = Path(run_git(root, 'rev-parse', '--path-format=absolute', '--git-common-dir').decode('utf-8').strip())
    return common.parent if common.name.lower() == '.git' else Path(root)


def short(text) -> str:
    return hashlib.sha256(text if isinstance(text, bytes) else text.encode('utf-8', 'surrogatepass')).hexdigest()[:20]


class Checkout:
    """A working tree's files by content. A changed or new file has the id git would give it, so a pass counts before
    and after the commit, and in every worktree that holds the same bytes. What git ignores is not among them."""

    def __init__(self, root):
        self.root = Path(os.path.abspath(root))
        self.prefix = os.path.normcase(str(self.root)) + os.sep
        self.taken = time.time_ns()
        self.names, self.ids = {}, {}                      # lower-case path -> the path as written; -> its id
        for entry in run_git(self.root, 'ls-files', '-s', '-z').split(b'\0'):
            if entry:
                head, name = entry.split(b'\t', 1)
                self.add(name.decode('utf-8', 'surrogateescape'), head.split(b' ')[1].decode())
        self.tracked, self.dirty = set(self.ids), []
        for entry in run_git(self.root, 'status', '--porcelain', '-z', '--untracked-files=all', '--no-renames').split(b'\0'):
            if entry:
                self.dirty.append(entry[3:].decode('utf-8', 'surrogateescape'))
        there = [n for n in self.dirty if os.path.isfile(self.root / n)]
        for name in set(self.dirty) - set(there):
            self.names.pop(name.lower(), None)
            self.ids.pop(name.lower(), None)
        if there:
            ids = run_git(self.root, 'hash-object', '--stdin-paths', text_in='\n'.join(there).encode('utf-8', 'surrogateescape'))
            for name, found in zip(there, ids.decode().split()):
                self.add(name, found)
        self.head = run_git(self.root, 'rev-parse', 'HEAD').decode().strip()
        self.order = sorted(self.ids)
        self.folders = {'': set()}                         # lower-case folder -> the names in it
        for path in self.order:
            while path:
                folder, _, name = path.rpartition('/')
                known = folder in self.folders
                self.folders.setdefault(folder, set()).add(name)
                path = '' if known else folder
        self.signs, self.hashed, self.by_name = {}, {}, None

    def add(self, name, found):
        self.names[name.lower()] = name
        self.ids[name.lower()] = found

    def relative(self, path) -> str | None:
        """An absolute path as a path in this checkout with forward slashes, or None for one outside of it."""
        full = os.path.abspath(path)
        if os.path.normcase(full) + os.sep == self.prefix:
            return ''
        return full[len(self.prefix):].replace(os.sep, '/') if os.path.normcase(full).startswith(self.prefix) else None

    def places(self, name) -> list[str]:
        """The files with this name, wherever they are."""
        if self.by_name is None:
            self.by_name = {}
            for path in self.order:
                self.by_name.setdefault(path.rpartition('/')[2], []).append(path)
        return self.by_name.get(name.lower(), [])

    def below(self, folder) -> list[str]:
        """The files under a folder, as lower-case paths."""
        start = folder.lower().rstrip('/') + '/' if folder else ''
        at = bisect.bisect_left(self.order, start)
        return self.order[at:bisect.bisect_left(self.order, start + '\U0010ffff', at)]

    def sign(self, kind: str, path: str) -> str:
        """What a path is now: a text that is another one after a change. Kinds: r read, a asked about (there? how
        large?), l a listed folder, t everything under a folder, g the state of the git repository."""
        found = self.signs.get((kind, path))
        if found is None:
            found = self.signs[kind, path] = self.make_sign(kind, path)
        return found

    def make_sign(self, kind, path):
        low = path.lower()
        if kind == 'g':
            return short(json.dumps([self.head, self.sign('t', ''), sorted(self.dirty)]))
        if kind == 't':
            return short('\n'.join(p + ' ' + self.ids[p] for p in self.below(low)))
        full = path if os.path.isabs(path) else os.path.join(self.root, path)
        inside = not os.path.isabs(path)
        if inside and kind == 'r' and low in self.ids:
            return self.ids[low]
        if inside and kind == 'l' and low in self.folders:
            return short('\n'.join(sorted(self.folders[low])))
        try:
            info = os.stat(full)
        except OSError:
            return '-'
        if os.path.isdir(full):
            if kind != 'l':
                return 'folder'
            try:
                return short('\n'.join(sorted(os.listdir(full))))
            except OSError:
                return '-'
        if kind == 'a':
            return 'file %d' % info.st_size if inside else 'file'
        if not inside:
            return '%d %d' % (info.st_size, info.st_mtime_ns)
        return self.hash_file(full, info)                  # ignored by git: something built or unpacked

    def hash_file(self, full, info):
        """The content of a file git knows nothing of. A Memory remembers it by size and time (hashes)."""
        key = (os.path.normcase(full), info.st_size, info.st_mtime_ns)
        if key not in self.hashed:
            digest = hashlib.sha256()
            with open(full, 'rb') as handle:
                for block in iter(lambda: handle.read(1 << 20), b''):
                    digest.update(block)
            self.hashed[key] = digest.hexdigest()[:20]
        return self.hashed[key]

    def changed_since_taken(self, path) -> bool:
        """Whether a file was written after this object was made: what a check read may then not be what is signed."""
        try:
            return os.stat(path if os.path.isabs(path) else os.path.join(self.root, path)).st_mtime_ns >= self.taken
        except OSError:
            return False

    def text(self, path) -> str:
        """A text file of the checkout, '' for one that is large, binary or gone."""
        try:
            full = self.root / path
            if full.stat().st_size > SCAN_LIMIT:
                return ''
            data = full.read_bytes()
        except OSError:
            return ''
        return '' if b'\0' in data else data.decode('utf-8', 'replace')


def strings_of(source: str) -> str:
    """The strings of a Python file, one a line: a path written as FOLDER / 'a' / 'b' as './a/b', comments and docstrings
    left out (they talk about files, they do not read them)."""
    try:
        tree = ast.parse(source)
    except (SyntaxError, ValueError):
        return source
    remarks = {id(n.value) for n in ast.walk(tree) if isinstance(n, ast.Expr)}
    found, seen = [], set(remarks)
    for node in ast.walk(tree):          # a chain's top comes first, so its parts are known when their turn comes
        if isinstance(node, ast.BinOp) and isinstance(node.op, ast.Div) and id(node) not in seen:
            words, at = [], node
            while isinstance(at, ast.BinOp) and isinstance(at.op, ast.Div):
                seen.add(id(at))
                if isinstance(at.right, ast.Constant) and isinstance(at.right.value, str):
                    words.append(at.right.value)
                    seen.add(id(at.right))
                else:
                    found.append('./' + '/'.join(reversed(words)) if words else '')
                    words = []
                at = at.left
            found.append('./' + '/'.join(reversed(words)) if words else '')
        elif isinstance(node, ast.Constant) and isinstance(node.value, str) and id(node) not in seen:
            found.append(node.value)
    return '\n'.join(text for text in found if text)


class Reach:
    """The files a text names, or a program may read: by the words of its command and of the scripts it runs, each
    looked up in the checkout. Used for what cannot be traced; it says too much rather than too little."""

    def __init__(self, checkout: Checkout):
        self.checkout, self.known, self.scanned, self.words = checkout, {}, {}, {}

    def place(self, word, folders):
        """A word as a path of the checkout: from its top, or from one of the folders."""
        word = word.replace('\\', '/').strip(':.!#&').lstrip('/') if not os.path.isabs(word) else word
        if os.path.isabs(word):
            found = self.checkout.relative(word)
            return found if found and self.there(found) else None
        if not word or word.startswith('-') or '://' in word:
            return None
        for folder in ('', *folders):
            path = os.path.normpath(os.path.join(folder, word)).replace(os.sep, '/') if folder else word.rstrip('/')
            if not path.startswith('..') and self.there(path):
                return path
        return None

    def there(self, path):
        return path.lower() in self.checkout.ids or path.lower() in self.checkout.folders

    def modules(self, text, folders):
        """The checkout's Python files a text imports, by the folders the tools and tests import from."""
        for match in IMPORT.finditer(text):
            for name in (match[1] or match[2]).split(','):
                name = name.strip().split(' ')[0].replace('.', '/')
                for folder in (*folders, *PYTHON_FOLDERS):
                    path = f'{folder}/{name}.py' if folder else name + '.py'
                    if name and path.lower() in self.checkout.ids:
                        yield self.checkout.names[path.lower()]
                        break

    def named(self, text, folders=(), scans=None):
        """(kind, path) of what a text names. A folder counts whole when the text also lists folders, or when none of
        its other words is a file in it."""
        words = set(WORD.findall(text))
        found, tops = set(), set()
        for word in words:
            if len(word) < 3 or not ('/' in word or '\\' in word or '.' in word):
                continue         # a bare word such as packages may be anything; strings_of() marks those that are paths
            path = self.place(word, folders)
            if path and path.lower() in self.checkout.ids:
                found.add(('r', self.checkout.names[path.lower()]))
            elif path:
                tops.add(path.rstrip('/'))
        files = [w.replace('\\', '/').lstrip('/') for w in words if '.' in w and len(w) > 3]
        lists = bool(SCANS.search(text)) if scans is None else scans
        for top in tops:
            inside = {self.checkout.names[p] for p in ((top + '/' + f).lower() for f in files) if p in self.checkout.ids}
            found |= {('r', p) for p in inside}
            if lists or not inside:
                found.add(('t', top))
        return found

    def of_script(self, path):
        """What a script of the checkout may read: itself, what it names, and the same for the modules it imports or,
        for a shell's script, for the scripts it names (it runs them)."""
        found, todo, seen = set(), [path], set()
        while todo:
            path = todo.pop()
            if path.lower() in seen:
                continue
            seen.add(path.lower())
            found.add(('r', path))
            if os.path.splitext(path)[1].lower() not in SCRIPTS:
                continue
            key = self.checkout.ids[path.lower()]
            if key not in self.known:
                text, folder = self.checkout.text(path), os.path.dirname(path)
                python = path.lower().endswith('.py')
                self.known[key] = (self.named(strings_of(text) if python else text, (folder,), bool(SCANS.search(text))),
                                   set(self.modules(text, (folder,))) if python else set())
            named, imported = self.known[key]
            found |= named
            todo += imported if path.lower().endswith('.py') else [p for k, p in named if k == 'r']
        return found

    def of_test(self, path):
        """What a test that was never traced may read: what it, its helpers and its harnesses name, and the tools it
        imports (those as files: what they read in turn is found once the test has run)."""
        found, todo, seen, words, top = set(), [path], set(), set(), path
        home = os.path.dirname(path).lower()
        while todo:
            path = todo.pop()
            if path.lower() in seen:
                continue
            seen.add(path.lower())
            found.add(('r', path))
            if os.path.dirname(path).lower() != home or os.path.splitext(path)[1].lower() not in SCRIPTS:
                continue
            if path not in self.scanned:       # a helper or a harness serves many tests
                text = self.checkout.text(path)
                strings, folders = strings_of(text) if path.lower().endswith('.py') else text, (home, os.path.dirname(home))
                named = self.named(strings, folders, bool(SCANS.search(text)))
                last = {w.replace('\\', '/').rpartition('/')[2].lower() for w in WORD.findall(strings)}
                self.scanned[path] = named, [p for k, p in named if k == 'r'] + list(self.modules(text, folders)), last
            named, more, last = self.scanned[path]
            found |= named
            words |= last
            todo += more
        self.words[top] = words
        return found

    def first_choice(self, path, changed):
        """For a test that has never run: (the changed files that it names by their path or by a file name no other file
        has, whether it only names a folder that holds one)."""
        named = self.of_test(path)
        hits = set(touches(self.checkout, [n for n in named if n[0] == 'r'], changed))
        hits |= {name for name in changed if os.path.basename(name).lower() in self.words[path]
                 and len(self.checkout.places(os.path.basename(name))) == 1}
        return sorted(hits), not hits and bool(touches(self.checkout, named, changed))

    def of_child(self, child, scripts):
        """What a program a test started may have read, beside what the tracing says."""
        command, folder = child['command'], child['folder']
        words = split_command(command) if isinstance(command, str) else command
        program = os.path.splitext(os.path.basename(child['executable'] or (words[0] if words else '')))[0].lower()
        here = self.checkout.relative(folder)
        # A file named on the command line is read, whatever else is known of the program: LuaJIT opens its script itself.
        given = {('r', self.checkout.names[p.lower()]) for p in (self.place(w, ()) for w in words)
                 if p and p.lower() in self.checkout.ids}
        if program == 'git':
            for word, before in zip(words[1:], words):
                if before == '-C':
                    folder = os.path.join(folder, word)
            place = self.checkout.relative(folder)
            harmless = place is None or place.lower().startswith('out/') or HARMLESS_GIT & set(words)
            return given if harmless else given | {('g', '')}
        if program in TELLS:
            return given
        folders = (here,) if here and not here.lower().startswith('out/') else ()
        found, texts = given, [w for w in words if re.search(r'\s', w)]   # code on the command line
        for word in words:
            path = self.place(word, folders)
            if path and path.lower() in self.checkout.ids:
                found |= self.of_script(self.checkout.names[path.lower()])
            elif path and path.count('/') > 0:
                found.add(('t', path))
            full = os.path.abspath(os.path.join(folder, word))
            if full in scripts:
                texts.append(scripts[full])
        for text in texts:
            for kind, path in self.named(text, folders) if text else ():
                found |= self.of_script(path) if kind == 'r' else {(kind, path)}
            for path in self.modules(text, folders):
                found |= self.of_script(path)
        return found


def split_command(line: str) -> list[str]:
    """A Windows command line's arguments, as programs get them."""
    if os.name != 'nt' or not line.strip():
        return line.split()
    import ctypes
    from ctypes import wintypes
    split = ctypes.windll.shell32.CommandLineToArgvW
    split.restype, split.argtypes = ctypes.POINTER(wintypes.LPWSTR), [wintypes.LPCWSTR, ctypes.POINTER(ctypes.c_int)]
    count = ctypes.c_int()
    found = split(line, ctypes.byref(count))
    try:
        return [found[i] for i in range(count.value)]
    finally:
        ctypes.windll.kernel32.LocalFree(ctypes.cast(found, ctypes.c_void_p))


def uninteresting() -> tuple[str, ...]:
    """Folders outside the checkout whose files belong to the tools: tools_state() speaks for them."""
    places = [sys.prefix, sys.base_prefix, sys.exec_prefix, site.getusersitepackages(), os.environ.get('SystemRoot'),
              os.environ.get('ProgramFiles'), os.environ.get('ProgramFiles(x86)'), os.environ.get('ProgramData')]
    places += [os.path.dirname(p) for p in map(find_program, ('luajit', 'node', 'git')) if p]
    return tuple(sorted({os.path.normcase(os.path.abspath(p)) + os.sep for p in places if p}))


def find_program(name) -> str | None:
    found = shutil.which(name)
    if not found and name == 'luajit':
        path = os.path.join(os.environ.get('LOCALAPPDATA', ''), 'Programs', 'LuaJIT', 'bin', 'luajit.exe')
        found = path if os.path.isfile(path) else None
    return found


def compiler_state() -> list:
    """The MSVC tools and Windows SDKs that are installed, read from their folders without starting anything."""
    found = []
    for base in (os.environ.get('ProgramFiles'), os.environ.get('ProgramFiles(x86)')):
        for path in sorted(Path(base).glob('Microsoft Visual Studio/*/*/VC/Tools/MSVC/*')) if base else ():
            found.append(path.name)
        kits = Path(base, 'Windows Kits', '10', 'Include') if base else None
        found += sorted(p.name for p in kits.iterdir()) if kits and kits.is_dir() else []
    return found


def tools_state() -> str:
    """The programs and libraries the checks run with, as a short text: a pass counts only with the same ones."""
    parts = [FORMAT, sys.version, os.name, getattr(sys, 'getwindowsversion', lambda: ())()[:3], compiler_state()]
    for folder in sorted({*site.getsitepackages(), site.getusersitepackages()}):
        if os.path.isdir(folder):
            parts.append(sorted(n for n in os.listdir(folder) if n.endswith(('.dist-info', '.egg-info', '.pth'))))
    for name in ('luajit', 'node', 'git', 'pwsh'):
        path = find_program(name)
        info = os.stat(path) if path else None
        parts.append([name, info.st_size, info.st_mtime_ns] if info else [name])
    own = ('NL_TRACE_FILES', 'NL_HIDDEN_DESKTOP', 'NL_TESTS_VISIBLE_DESKTOP', 'NL_CHECK_CACHE')
    parts.append(sorted((k, v) for k, v in os.environ.items() if k.startswith('NL_') and k not in own))
    return short(json.dumps(parts, default=str))


def inputs_of(checkout: Checkout, reach: Reach, data: dict, outside: tuple[str, ...]) -> list[list[str]]:
    """The signed inputs of one run of suite_worker.py: [[kind, path, sign], ...]."""
    wanted = set()
    searched = {os.path.normcase(os.path.abspath(p)) for p in os.environ.get('PATH', '').split(os.pathsep) if p}
    for kind, paths in (('r', data['read']), ('a', data['asked']), ('l', data['listed'])):
        for path in paths:
            if '__pycache__' in path:
                try:
                    path = importlib.util.source_from_cache(path)
                except ValueError:
                    continue
            place = checkout.relative(path)
            if place is None:
                # A program looked for along PATH is none of the test's files; tools_state() has the ones that count.
                if not os.path.normcase(path).startswith(outside) and os.path.normcase(os.path.dirname(path)) not in searched:
                    wanted.add((kind, path))
            elif place.split('/')[0].lower() != '.git':
                wanted.add((kind, checkout.names.get(place.lower(), place)))
    for child in data['children']:
        wanted |= reach.of_child(child, data['scripts'])
    trees = tuple(p.lower() + '/' for k, p in wanted if k == 't')
    return [[k, p, checkout.sign(k, p)] for k, p in sorted(wanted)
            if k in 'tg' or not trees or not p.lower().startswith(trees)]


class Memory:
    """The passes, in one SQLite file. Losing it costs time, never a check: what is not there runs."""

    def __init__(self, path):
        self.path = Path(path)
        self.path.parent.mkdir(parents=True, exist_ok=True)
        try:
            self.open()
        except sqlite3.DatabaseError:                      # a damaged file: begin again
            self.db.close()
            self.path.replace(self.path.with_suffix('.damaged'))
            self.open()

    def open(self):
        self.db = sqlite3.connect(self.path, timeout=30, isolation_level=None)
        self.db.execute('CREATE TABLE IF NOT EXISTS passes (name TEXT, tools TEXT, made REAL, data BLOB)')
        self.db.execute('CREATE INDEX IF NOT EXISTS by_name ON passes (name, made)')

    def close(self):
        self.db.close()

    def all(self, name) -> list[dict]:
        """The passes of a check, the newest first, whatever tools they were made with ('tools' says)."""
        return [{**json.loads(zlib.decompress(data)), 'tools': tools, 'made': made} for tools, made, data in
                self.db.execute('SELECT tools, made, data FROM passes WHERE name = ? ORDER BY made DESC', (name,))]

    def names(self) -> set[str]:
        return {row[0] for row in self.db.execute('SELECT DISTINCT name FROM passes')}

    def put(self, name, tools, data):
        packed = zlib.compress(json.dumps(data, separators=(',', ':')).encode('utf-8'), 6)
        self.db.execute('BEGIN IMMEDIATE')
        self.db.execute('INSERT INTO passes VALUES (?, ?, ?, ?)', (name, tools, time.time(), packed))
        self.db.execute('DELETE FROM passes WHERE name = ? AND rowid NOT IN '
                        '(SELECT rowid FROM passes WHERE name = ? ORDER BY made DESC LIMIT ?)', (name, name, KEPT))
        self.db.execute('COMMIT')


def still_true(checkout: Checkout, tools: str, entry: dict) -> bool:
    """Whether everything a remembered pass read is as it was, and so are the tools."""
    return entry['tools'] == tools and all(checkout.sign(kind, path) == sign for kind, path, sign in entry['inputs'])


def all_inputs(entries) -> list:
    """What all tests of a file read when they last ran. A file that ran in parts has an entry for each part; `entries` are
    the newest first, and an older one counts while it holds a test that no newer one has."""
    seen, found = set(), []
    for entry in entries:
        if not seen.issuperset(entry['tests']):
            seen.update(entry['tests'])
            found += entry['inputs']
    return found


def touches(checkout: Checkout, inputs, changed: dict[str, str]) -> list[str]:
    """Which of the changed files (path -> 'M', or 'N' for one that came or went) the inputs hold."""
    found = set()
    low = {p.lower(): p for p in changed}
    folders = {}
    for path, kind in changed.items():
        if kind == 'N':
            folders.setdefault(os.path.dirname(path).lower(), path)
    for kind, path, *_ in inputs:
        key = path.lower()
        if kind in 'ra' and key in low:
            found.add(low[key])
        elif kind == 'l' and key in folders:
            found.add(folders[key])
        elif kind == 't':
            found |= {p for p in changed if not key or p.lower().startswith(key + '/')}
    return sorted(found)
