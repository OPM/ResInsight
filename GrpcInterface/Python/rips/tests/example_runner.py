"""Run a Python example and stop the processes it leaves running.

Usage: example_runner.py <example> [arguments...]

All processes started by the example, for instance ResInsight instances started
with rips.Instance.launch(), are tracked through their Popen objects. When the
example finishes, the processes that are still running are stopped. As the
runner owns the Popen objects, a process that already exited is never signalled,
so a reused PID can not hit an unrelated process.
"""

import atexit
import runpy
import subprocess
import sys
from pathlib import Path

example, *arguments = sys.argv[1:]

_started_processes: list[subprocess.Popen] = []
_original_init = subprocess.Popen.__init__


def _recording_init(self, *args, **kwargs):
    _original_init(self, *args, **kwargs)
    _started_processes.append(self)


def _stop_started_processes():
    for process in _started_processes:
        if process.poll() is not None:
            continue
        if sys.platform == "win32":
            subprocess.run(
                ["taskkill", "/F", "/T", "/PID", str(process.pid)],
                capture_output=True,
                check=False,
            )
        else:
            process.kill()
        try:
            process.wait(timeout=10)
        except subprocess.TimeoutExpired:
            pass


subprocess.Popen.__init__ = _recording_init
atexit.register(_stop_started_processes)

# Match "python example.py", where the script folder is the first sys.path entry
sys.path[0] = str(Path(example).resolve().parent)
sys.argv = [example, *arguments]
runpy.run_path(example, run_name="__main__")
