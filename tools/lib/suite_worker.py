"""Runs tests of one module in a process of its own and writes down what they did: each test's result and time, the
processor time and memory of everything they started, the files they looked at and the programs they ran.
tools/check.py starts it and remembers a pass by those files; see suite_worker.py.md.

usage: python tools/lib/suite_worker.py <request.json>
"""
import ctypes
import functools
import importlib.util
import json
import os
import sys
import time
import traceback
import unittest

SCRIPTS = ('.ps1', '.psm1', '.py', '.bat', '.cmd', '.sh', '.lua', '.js', '.cjs', '.mjs')
SCRIPT_LIMIT = 1 << 20   # a script a test wrote for a program it starts, kept with the record up to this size


class Trace:
    """The files, folders and programs the tests of this process used. What lies in the scratch folder, and what a
    test wrote itself, is left out: it follows from the rest."""

    def __init__(self, scratch):
        self.scratch = os.path.normcase(os.path.abspath(scratch)) + os.sep
        self.read, self.asked, self.listed, self.written = {}, {}, {}, set()
        self.children, self.scripts, self.folders = {}, {}, {}
        self.known = set()       # absolute names, as given, that are already noted
        self.busy = False

    def place(self, path):
        """(comparison key, absolute path), or None for what is no file name or lies in the scratch folder."""
        try:
            path = os.fsdecode(path)
        except TypeError:
            return None          # a file descriptor
        if not path or '\0' in path or path.startswith('\\\\.\\') or path.lower() == 'nul':
            return None
        full = os.path.abspath(path)
        key = os.path.normcase(full)
        return None if (key + os.sep).startswith(self.scratch) else (key, full)

    def note(self, table, path):
        found = self.place(path)
        if found and found[0] not in self.written:
            table.setdefault(*found)

    def opened(self, path, flags):
        if isinstance(path, int):
            return
        if (flags or 0) & (os.O_WRONLY | os.O_RDWR):
            found = self.place(path)
            if found and found[0] not in self.read:
                self.written.add(found[0])
            return
        if type(path) is str:
            if path in self.known:
                return
            if os.path.isabs(path):
                self.known.add(path)
        self.note(self.read, path)

    def started(self, executable, command, folder):
        line = command if isinstance(command, str) else [os.fsdecode(a) for a in command]
        folder = os.path.abspath(os.fsdecode(folder) if folder else os.getcwd())
        self.folders[os.path.normcase(folder)] = folder
        key = (str(executable or ''), line if isinstance(line, str) else '\0'.join(line), folder)
        if key in self.children:
            return
        self.children[key] = {'executable': key[0], 'command': line, 'folder': folder}
        # A script that the test wrote is gone when check.py looks at what the program could read: keep its text.
        for word in line.replace('"', ' ').split() if isinstance(line, str) else line:
            if word.lower().endswith(SCRIPTS):
                full = os.path.abspath(os.path.join(folder, word))
                if os.path.normcase(full).startswith(self.scratch) and full not in self.scripts \
                        and os.path.isfile(full) and os.path.getsize(full) <= SCRIPT_LIMIT:
                    with open(full, encoding='utf-8', errors='replace') as handle:
                        self.scripts[full] = handle.read()

    def hook(self, event, args):
        """An audit hook: Python calls it at every open, listing and program start, whichever library does it."""
        if event == 'open':
            if not self.busy:
                self.guard(self.opened, args[0], args[2])
        elif event in ('os.listdir', 'os.scandir'):
            # Python's own search for a module lists tools and tools/tests: that is no question about their content.
            if not self.busy and not sys._getframe(1).f_code.co_filename.startswith('<frozen importlib'):
                self.guard(self.note, self.listed, args[0] if args[0] is not None else '.')
        elif event == 'subprocess.Popen':
            self.guard(self.started, *args[:3])
        elif event in ('_winapi.CopyFile2', 'os.link', 'os.rename'):   # shutil.copy2 on Windows opens nothing itself
            if not self.busy:
                self.guard(self.opened, args[0], os.O_RDONLY)
                self.guard(self.opened, args[1], os.O_WRONLY)
        elif event == 'ctypes.dlopen' and not self.busy and isinstance(args[0], str) and os.path.dirname(args[0]):
            self.guard(self.opened, args[0], os.O_RDONLY)

    def guard(self, action, *args):
        """Tracing never changes what a test sees: an error here is dropped, and what it does itself is not noted."""
        before, self.busy = self.busy, True
        try:
            action(*args)
        except Exception:        # noqa: BLE001 - a name the tracer cannot read is the test's business
            pass
        finally:
            self.busy = before

    def watch(self):
        """Also notes questions about files (is it there, how large is it), which raise no audit event."""
        for module, names in ((os, ('stat', 'lstat', 'access')),
                              (os.path, ('exists', 'lexists', 'isfile', 'isdir', 'islink', 'isjunction'))):
            for name in names:
                original = getattr(module, name, None)
                if original is not None:
                    setattr(module, name, self.watched(original))
        sys.addaudithook(self.hook)

    def watched(self, original):
        @functools.wraps(original)
        def asks(path, *args, **kwargs):
            if not self.busy and not isinstance(path, int):
                self.guard(self.note, self.asked, path)
            return original(path, *args, **kwargs)
        for group in (os.supports_follow_symlinks, os.supports_dir_fd, os.supports_fd, os.supports_effective_ids):
            if original in group:
                group.add(asks)
        return asks

    def lua_files(self, path):
        """What the LuaJIT processes opened (suite_trace.lua): absolute names as they are, a relative one in each folder
        a program was started in where such a file is."""
        if not os.path.isfile(path):
            return
        with open(path, encoding='utf-8', errors='replace') as handle:
            names = set(handle.read().splitlines())
        for name in names:
            for folder in ('',) if os.path.isabs(name) else self.folders.values():
                if os.path.exists(os.path.join(folder, name)):
                    self.note(self.read, os.path.join(folder, name))

    def compiled_files(self, folder):
        """What cl.exe read, from the lists it wrote (/sourceDependencies)."""
        for name in os.listdir(folder) if os.path.isdir(folder) else ():
            try:
                with open(os.path.join(folder, name), encoding='utf-8-sig') as handle:
                    data = json.load(handle)['Data']
            except (OSError, ValueError, KeyError):
                continue
            for path in [data.get('Source', ''), *data.get('Includes', [])]:
                self.note(self.read, path)


class Result(unittest.TextTestResult):
    """Each test's outcome and time, beside unittest's own report."""

    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)
        self.outcomes, self.bad, self.groups, self.began = {}, [], {}, 0.0

    def startTest(self, test):
        super().startTest(test)
        self.began = time.perf_counter()

    def stopTest(self, test):
        self.outcomes.setdefault(test.id(), ['ok', 0.0, ''])[1] = round(time.perf_counter() - self.began, 4)
        super().stopTest(test)

    def put(self, test, outcome, reason=''):
        if isinstance(test, unittest.TestCase):
            self.outcomes[test.id()] = [outcome, 0.0, reason]
        else:                    # a class's or a module's fixture: it speaks for every test it holds
            self.groups[test.id()] = [outcome, reason]

    def broke(self, test, kind, error):
        self.put(test, 'bad', kind)
        self.bad.append([test.id(), kind, self._exc_info_to_string(error, test) if isinstance(test, unittest.TestCase)
                         else ''.join(traceback.format_exception(*error))])

    def addError(self, test, error):
        super().addError(test, error)
        self.broke(test, 'ERROR', error)

    def addFailure(self, test, error):
        super().addFailure(test, error)
        self.broke(test, 'FAIL', error)

    def addSubTest(self, test, subtest, error):
        super().addSubTest(test, subtest, error)
        if error is not None:
            kind = 'FAIL' if issubclass(error[0], test.failureException) else 'ERROR'
            self.outcomes[test.id()] = ['bad', 0.0, kind]
            self.bad.append([subtest.id(), kind, self._exc_info_to_string(error, test)])

    def addSkip(self, test, reason):
        super().addSkip(test, reason)
        if self.outcomes.get(test.id(), ['ok'])[0] != 'bad':
            self.put(test, 'skip', str(reason))

    def addExpectedFailure(self, test, error):
        super().addExpectedFailure(test, error)
        self.put(test, 'ok', 'expected failure')

    def addUnexpectedSuccess(self, test):
        super().addUnexpectedSuccess(test)
        self.put(test, 'bad', 'UNEXPECTED SUCCESS')
        self.bad.append([test.id(), 'UNEXPECTED SUCCESS', ''])


def own_job():
    """Puts this process, and so everything it starts, into a job object that ends with it, and returns a function that
    says what the job has used: [processor seconds, most memory in MB, processes]. None where there are no jobs."""
    if os.name != 'nt':
        return None
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'hidden_desktop.py')
    spec = importlib.util.spec_from_file_location('nl_suite_desktop', path)
    desktop = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(desktop)
    kernel32, wintypes = desktop.kernel32, desktop.wintypes
    ask = kernel32.QueryInformationJobObject
    ask.restype, ask.argtypes = wintypes.BOOL, [wintypes.HANDLE, ctypes.c_int, ctypes.c_void_p, wintypes.DWORD, ctypes.c_void_p]

    class Accounting(ctypes.Structure):   # JOBOBJECT_BASIC_ACCOUNTING_INFORMATION
        _fields_ = [('user', ctypes.c_int64), ('kernel', ctypes.c_int64), ('period_user', ctypes.c_int64),
                    ('period_kernel', ctypes.c_int64), ('faults', wintypes.DWORD), ('processes', wintypes.DWORD),
                    ('active', wintypes.DWORD), ('terminated', wintypes.DWORD)]

    extended = desktop.JobObjectExtendedLimitInformation
    limits = desktop.JOBOBJECT_EXTENDED_LIMIT_INFORMATION()
    limits.BasicLimitInformation.LimitFlags = desktop.JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
    job = kernel32.CreateJobObjectW(None, None)
    if not job or not kernel32.SetInformationJobObject(job, extended, ctypes.byref(limits), ctypes.sizeof(limits)) \
            or not kernel32.AssignProcessToJobObject(job, kernel32.GetCurrentProcess()):
        return None

    def used():
        times, peak = Accounting(), desktop.JOBOBJECT_EXTENDED_LIMIT_INFORMATION()
        ask(job, 1, ctypes.byref(times), ctypes.sizeof(times), None)
        ask(job, extended, ctypes.byref(peak), ctypes.sizeof(peak), None)
        return [round((times.user + times.kernel) / 1e7, 3), peak.PeakJobMemoryUsed >> 20, times.processes]
    return used


def flat(suite):
    for item in suite:
        if isinstance(item, unittest.TestSuite):
            yield from flat(item)
        else:
            yield item


def fixture_of(result, test):
    """The outcome of the class's or module's fixture that kept a test from starting. Without one the test is lost."""
    kind = type(test)
    for name in ('setUpClass (%s.%s)' % (kind.__module__, kind.__qualname__), 'setUpModule (%s)' % kind.__module__):
        if name in result.groups:
            outcome, reason = result.groups[name]
            return [outcome, 0.0, reason]
    return ['lost', 0.0, 'never started']


def run(request):
    used = own_job()
    # The search path of `python -m unittest discover -s tests` run in the group's folder.
    group, tests = request['group'], os.path.join(request['group'], 'tests')
    os.chdir(group)
    sys.path[0:1] = [tests, group]
    sys.argv = ['python -m unittest']
    trace = Trace(request['scratch'])
    trace.watch()
    began = time.perf_counter()
    loaded = list(flat(unittest.defaultTestLoader.loadTestsFromName(request['module'])))
    imported = time.perf_counter() - began
    if request.get('only') is None:
        left_out = set(request.get('without') or ())
        chosen = [t for t in loaded if t.id() not in left_out]
    else:
        wanted = set(request['only'])
        chosen = [t for t in loaded if t.id() in wanted]
    result = unittest.TextTestRunner(verbosity=1, resultclass=Result).run(unittest.TestSuite(chosen))
    trace.busy = True            # from here on this process reads for itself
    for test in chosen:          # what a class's fixture skipped or broke was never started
        result.outcomes.setdefault(test.id(), fixture_of(result, test))
    trace.lua_files(request['lua_trace'])
    trace.compiled_files(request['compiled'])
    data = {'module': request['module'], 'loaded': [t.id() for t in loaded], 'results': result.outcomes,
            'bad': result.bad, 'import': round(imported, 3), 'seconds': round(time.perf_counter() - began, 3),
            'used': used() if used else None, 'read': sorted(trace.read.values()),
            'asked': sorted(v for k, v in trace.asked.items() if k not in trace.read and k not in trace.written),
            'listed': sorted(trace.listed.values()), 'children': list(trace.children.values()), 'scripts': trace.scripts}
    temporary = request['result'] + '.tmp'
    with open(temporary, 'w', encoding='utf-8') as handle:
        json.dump(data, handle)
    os.replace(temporary, request['result'])
    return 0 if result.wasSuccessful() else 1


def main(argv):
    if len(argv) != 1:
        print('usage: python tools/lib/suite_worker.py <request.json>', file=sys.stderr)
        return 2
    with open(argv[0], encoding='utf-8') as handle:
        request = json.load(handle)
    return run(request)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
