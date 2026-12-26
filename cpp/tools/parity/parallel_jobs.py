"""Run the independent cases of a fixture pack in parallel worker processes.

A pack builds each of its cases from nothing but its own inputs, so the cases can be built in any order and the pack
is the same bytes: the results come back in the order of the jobs, and the pack is written from them as before.
"""

import os
from collections.abc import Callable, Sequence
from concurrent.futures import ProcessPoolExecutor
from multiprocessing import get_context

JOBS_VARIABLE = "ITB_PARITY_JOBS"  # worker count; 1 runs everything in this process (debugging, profiling)

type Job[T] = tuple[Callable[..., T], tuple[object, ...]]  # a module-level function and its arguments


def worker_count(job_count: int) -> int:
    """Workers to start: ITB_PARITY_JOBS, else one per CPU core; never more than there are jobs."""
    requested = int(os.environ.get(JOBS_VARIABLE, "0")) or os.cpu_count() or 1
    return max(1, min(requested, job_count))


def _call[T](job: Job[T]) -> T:
    function, arguments = job
    return function(*arguments)


def run_jobs[T](jobs: Sequence[Job[T]]) -> list[T]:
    """The result of every job, in the order of the jobs. Functions and arguments must be picklable."""
    workers = worker_count(len(jobs))
    if workers == 1:
        return [_call(job) for job in jobs]
    with ProcessPoolExecutor(workers, mp_context=get_context("spawn")) as pool:
        return list(pool.map(_call, jobs))
