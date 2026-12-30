"""How much of this computer a check or a build may take. Somebody who works or plays on it comes first: then a few jobs
at idle priority, else up to half of the processors, never more than LIMIT. See courtesy.py.md.

usage: python tools/lib/courtesy.py [--number]    # prints the number of jobs, and why; --number: only the number
"""
from __future__ import annotations

import ctypes
import os
import sys

LIMIT, FEW = 12, 4
AWAY = 300.0                 # seconds without a key or the mouse after which nobody is at the computer
SPARE = 4096                 # MiB of memory left alone: below it nothing new starts
EACH = 1024                  # MiB a job may need: a compiler on a large source file
USERS_GAME = '\\steamapps\\common\\garrysmod\\'   # the game a person plays; test copies lie in other folders
IDLE_PRIORITY_CLASS = 0x40

if os.name == 'nt':
    from ctypes import wintypes

    import machine_load

    class _LastInput(ctypes.Structure):
        _fields_ = [('size', wintypes.UINT), ('ticks', wintypes.DWORD)]

    _kernel, _user = ctypes.WinDLL('kernel32', use_last_error=True), ctypes.WinDLL('user32', use_last_error=True)
    _kernel.OpenProcess.restype = _kernel.GetCurrentProcess.restype = wintypes.HANDLE
    _kernel.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
    _kernel.QueryFullProcessImageNameW.argtypes = [wintypes.HANDLE, wintypes.DWORD, wintypes.LPWSTR,
                                                   ctypes.POINTER(wintypes.DWORD)]
    _kernel.CloseHandle.argtypes = [wintypes.HANDLE]
    _kernel.SetPriorityClass.argtypes = [wintypes.HANDLE, wintypes.DWORD]
    _kernel.GetTickCount.restype = wintypes.DWORD


def seconds_away() -> float:
    """How long ago the last key or mouse movement was; a very long time where that cannot be asked."""
    if os.name == 'nt':
        last = _LastInput(size=ctypes.sizeof(_LastInput))
        if _user.GetLastInputInfo(ctypes.byref(last)):
            return ((_kernel.GetTickCount() - last.ticks) & 0xFFFFFFFF) / 1000.0
    return float('inf')


def games() -> list[str]:
    """The program file of every Garry's Mod that runs, lower case."""
    found = []
    for pid, (_, name) in machine_load.process_entries().items() if os.name == 'nt' else ():
        if name.lower() in ('gmod.exe', 'gmod_win64.exe'):
            handle = _kernel.OpenProcess(0x1000, False, pid)   # PROCESS_QUERY_LIMITED_INFORMATION
            if handle:
                text, size = ctypes.create_unicode_buffer(1024), wintypes.DWORD(1024)
                if _kernel.QueryFullProcessImageNameW(handle, 0, text, ctypes.byref(size)):
                    found.append(text.value.lower())
                _kernel.CloseHandle(handle)
    return found


def game_running() -> bool:
    """Whether the user's own game runs, told by its folder: a test copy's does not count."""
    return any(USERS_GAME in path for path in games())


def jobs() -> tuple[int, str]:
    """(jobs, why): what may run at the same time now, by the people, the processors and the memory."""
    count, why = by_people()
    fit = max(1, (min(machine_load.free_memory()) - SPARE) // EACH) if os.name == 'nt' else count
    return (fit, 'little memory is free') if fit < count else (count, why)


def by_people() -> tuple[int, str]:
    count = os.cpu_count() or 2
    if os.environ.get('GITHUB_ACTIONS') == 'true':
        return count, 'a build server'
    few = max(1, min(FEW, count // 4))
    if game_running():
        return few, 'the game runs'
    if seconds_away() < AWAY:
        return few, 'somebody is at the computer'
    return max(1, min(LIMIT, count // 2)), 'nobody is at the computer'


def room() -> bool:
    """Whether there is memory for one more job."""
    return os.name != 'nt' or min(machine_load.free_memory()) > SPARE


def step_back() -> None:
    """Gives this process, and so all it starts, idle priority: it runs on what others leave. Not on a build server."""
    if os.name == 'nt' and os.environ.get('GITHUB_ACTIONS') != 'true':
        _kernel.SetPriorityClass(_kernel.GetCurrentProcess(), IDLE_PRIORITY_CLASS)


if __name__ == '__main__':
    number, why = jobs()
    print(number if '--number' in sys.argv[1:] else f'{number} at once: {why}')
