"""Run a program once and measure its wall-clock time and peak resident memory (P8.3, docs/cpp_port/PLAN.md 4.2.1).

No extra package: on Linux and macOS the peak is the maximum resident set of the finished child (`os.wait4`); on
Windows it is the peak committed memory of the largest process in the child's tree, read from a job object (ctypes):
the child starts suspended, joins a new job, then runs, so a venv's python.exe launcher and the real interpreter it
starts are both in the job.
"""

import os
import subprocess
import sys
import time
from collections.abc import Sequence
from dataclasses import dataclass
from pathlib import Path

BYTES_PER_KIBIBYTE = 1024
BYTES_PER_MEGABYTE = 1024 * 1024  # memory is reported in MB of 2^20 bytes, as the task manager and `top` show it


@dataclass(frozen=True)
class ProcessMeasurement:
    """One finished run of a program: its exit code, wall-clock seconds (with process start) and peak memory (resident
    on Linux and macOS, committed on Windows)."""

    exit_code: int
    seconds: float
    peak_memory_bytes: int

    @property
    def peak_memory_megabytes(self) -> float:
        """The peak memory in MB (2^20 bytes)."""
        return self.peak_memory_bytes / BYTES_PER_MEGABYTE


if sys.platform == "win32":
    import ctypes
    from ctypes import wintypes

    CREATE_SUSPENDED = 0x4  # the child starts only after it joined the job, so whatever it starts joins too
    # Access rights: join a job (set quota, terminate), resume, read the exit code.
    PROCESS_ACCESS_FOR_JOB = 0x0100 | 0x0001 | 0x0800 | 0x1000
    INHERIT_HANDLE = False  # OpenProcess's bInheritHandle: the handle is for this process only
    JOB_OBJECT_EXTENDED_LIMIT_INFORMATION_CLASS = 9  # JobObjectExtendedLimitInformation
    NT_SUCCESS = 0  # NTSTATUS STATUS_SUCCESS

    class _JobBasicLimits(ctypes.Structure):
        """JOBOBJECT_BASIC_LIMIT_INFORMATION of winnt.h."""

        _fields_ = (
            ("PerProcessUserTimeLimit", ctypes.c_int64),
            ("PerJobUserTimeLimit", ctypes.c_int64),
            ("LimitFlags", wintypes.DWORD),
            ("MinimumWorkingSetSize", ctypes.c_size_t),
            ("MaximumWorkingSetSize", ctypes.c_size_t),
            ("ActiveProcessLimit", wintypes.DWORD),
            ("Affinity", ctypes.c_size_t),
            ("PriorityClass", wintypes.DWORD),
            ("SchedulingClass", wintypes.DWORD),
        )

    class _JobExtendedLimits(ctypes.Structure):
        """JOBOBJECT_EXTENDED_LIMIT_INFORMATION of winnt.h (IO_COUNTERS are six 64-bit counters)."""

        _fields_ = (
            ("BasicLimitInformation", _JobBasicLimits),
            ("IoInfo", ctypes.c_uint64 * 6),
            ("ProcessMemoryLimit", ctypes.c_size_t),
            ("JobMemoryLimit", ctypes.c_size_t),
            ("PeakProcessMemoryUsed", ctypes.c_size_t),
            ("PeakJobMemoryUsed", ctypes.c_size_t),
        )

    _KERNEL32 = ctypes.WinDLL("kernel32", use_last_error=True)
    _NTDLL = ctypes.WinDLL("ntdll")
    # Declared types: without them ctypes returns an int and cuts a 64-bit handle to 32 bits.
    _KERNEL32.OpenProcess.argtypes = (wintypes.DWORD, wintypes.BOOL, wintypes.DWORD)
    _KERNEL32.OpenProcess.restype = wintypes.HANDLE
    _KERNEL32.CreateJobObjectW.argtypes = (wintypes.LPVOID, wintypes.LPCWSTR)
    _KERNEL32.CreateJobObjectW.restype = wintypes.HANDLE
    _KERNEL32.AssignProcessToJobObject.argtypes = (wintypes.HANDLE, wintypes.HANDLE)
    _KERNEL32.AssignProcessToJobObject.restype = wintypes.BOOL
    _KERNEL32.QueryInformationJobObject.argtypes = (
        wintypes.HANDLE,
        ctypes.c_int,
        wintypes.LPVOID,
        wintypes.DWORD,
        wintypes.LPDWORD,
    )
    _KERNEL32.QueryInformationJobObject.restype = wintypes.BOOL
    _KERNEL32.CloseHandle.argtypes = (wintypes.HANDLE,)
    _KERNEL32.CloseHandle.restype = wintypes.BOOL
    _NTDLL.NtResumeProcess.argtypes = (wintypes.HANDLE,)
    _NTDLL.NtResumeProcess.restype = ctypes.c_long

    def _checked_handle(handle: int | None) -> int:
        """The handle; the last Windows error when the call that returned it failed (no handle)."""
        if not handle:
            raise ctypes.WinError(ctypes.get_last_error())
        return handle

    def _peak_process_memory_bytes(job_handle: int) -> int:
        """The highest committed memory any process of the job used."""
        limits = _JobExtendedLimits()
        if not _KERNEL32.QueryInformationJobObject(
            job_handle, JOB_OBJECT_EXTENDED_LIMIT_INFORMATION_CLASS, ctypes.byref(limits), ctypes.sizeof(limits), None
        ):
            raise ctypes.WinError(ctypes.get_last_error())
        return int(limits.PeakProcessMemoryUsed)

    def _wait_measuring_peak_memory(process: subprocess.Popen[bytes]) -> tuple[int, int]:
        """Puts the suspended process into a new job, resumes it and waits; its exit code and the peak committed memory
        of the largest process of its tree (a venv's python.exe only starts the real interpreter as its child)."""
        process_handle = _checked_handle(_KERNEL32.OpenProcess(PROCESS_ACCESS_FOR_JOB, INHERIT_HANDLE, process.pid))
        job_handle = _checked_handle(_KERNEL32.CreateJobObjectW(None, None))
        try:
            if not _KERNEL32.AssignProcessToJobObject(job_handle, process_handle):
                process.kill()
                raise ctypes.WinError(ctypes.get_last_error())
            resume_status = _NTDLL.NtResumeProcess(process_handle)
            if resume_status != NT_SUCCESS:
                process.kill()
                raise OSError(f"NtResumeProcess failed with status {resume_status:#x}")
            exit_code = process.wait()
            return exit_code, _peak_process_memory_bytes(job_handle)
        finally:
            _KERNEL32.CloseHandle(job_handle)
            _KERNEL32.CloseHandle(process_handle)

    _CREATION_FLAGS = CREATE_SUSPENDED

else:

    def _max_resident_set_bytes(max_resident_set: int) -> int:
        """`ru_maxrss` in bytes: macOS reports bytes, Linux KiB."""
        return max_resident_set if sys.platform == "darwin" else max_resident_set * BYTES_PER_KIBIBYTE

    def _wait_measuring_peak_memory(process: subprocess.Popen[bytes]) -> tuple[int, int]:
        """Waits for the process (reaped here, so its own resource usage is read); its exit code and peak resident
        memory in bytes."""
        _, wait_status, resource_usage = os.wait4(process.pid, 0)
        exit_code = os.waitstatus_to_exitcode(wait_status)
        process.returncode = exit_code  # reaped by os.wait4: Popen must not wait for it again
        return exit_code, _max_resident_set_bytes(resource_usage.ru_maxrss)

    _CREATION_FLAGS = 0


def run_measured(command: Sequence[str], working_dir: Path) -> ProcessMeasurement:
    """Runs a command (its console output discarded) and measures its wall-clock time and peak memory."""
    start_seconds = time.perf_counter()
    with subprocess.Popen(
        command,
        cwd=working_dir,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
        creationflags=_CREATION_FLAGS,
    ) as process:
        exit_code, peak_memory_bytes = _wait_measuring_peak_memory(process)
    return ProcessMeasurement(exit_code, time.perf_counter() - start_seconds, peak_memory_bytes)
