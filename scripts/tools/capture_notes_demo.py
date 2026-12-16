"""
Records a short demo of the Notes dock in ResInsight: add notes to two objects, then switch between them.

Drives the real ResInsight GUI with Windows UI Automation (pywinauto), grabs the window with mss and encodes the
frames to MP4 with ffmpeg. The Notes dock must be visible in the saved dock layout (View/Windows > Notes).
Do not touch mouse or keyboard while it runs (about 30 seconds).

    pip install pywinauto mss pillow
    python capture_notes_demo.py --exe M:\\path\\to\\build\\ResInsight.exe --case path\\to\\model.EGRID --out notes_demo.mp4
"""

import argparse
import re
import shutil
import subprocess
import tempfile
import threading
import time
from pathlib import Path

import mss
from PIL import Image
from pywinauto import Application
from pywinauto.keyboard import send_keys

FPS = 10

NOTE_A = "# Base case grid\n\nImported from the **reservoir model**.\n\n- faults checked\n- LGR verified\n"
NOTE_B = "## 3D view\n\nShows *pressure* at the last time step.\n\n1. compare to history\n2. export picture for report\n"


class Recorder:
    """Grabs a screen region at a fixed frame rate. Dropped frames are filled by repeating the last one."""

    def __init__(self, region, out_dir: Path):
        self.region = region
        self.out_dir = out_dir
        self.stop_event = threading.Event()
        self.thread = threading.Thread(target=self._run, daemon=True)
        self.frame_count = 0

    def start(self):
        self.thread.start()

    def stop(self):
        self.stop_event.set()
        self.thread.join()

    def _run(self):
        start = time.perf_counter()
        last_index = -1
        with getattr(mss, "MSS", mss.mss)() as sct:
            while not self.stop_event.is_set():
                index = int((time.perf_counter() - start) * FPS)
                if index <= last_index:
                    time.sleep(0.005)
                    continue
                shot = sct.grab(self.region)
                image = Image.frombytes("RGB", shot.size, shot.bgra, "raw", "BGRX")
                for i in range(last_index + 1, index + 1):
                    image.save(self.out_dir / f"f{i:06d}.jpg", quality=88)
                last_index = index
        self.frame_count = last_index + 1


def find_tree_item(win, title):
    return win.child_window(
        title_re=re.escape(title), control_type="TreeItem", found_index=0
    )


def select_tree_item(win, title, pause=1.5):
    find_tree_item(win, title).click_input()
    time.sleep(pause)


def notes_toggle_button(win):
    # The notes panel has a single button that reads "Edit" in view mode and "View" in edit mode
    for ctl in win.descendants(control_type="Button"):
        if (
            ctl.window_text() in ("Edit", "View")
            and ctl.rectangle().left > win.rectangle().width() // 2
        ):
            return ctl
    raise RuntimeError("Notes toggle button not found. Is the Notes dock visible?")


def type_note(win, text):
    button = notes_toggle_button(win)
    assert button.window_text() == "Edit"
    button.click_input()
    time.sleep(1.0)

    # The editor fills the notes dock below the header with the toggle button
    rect = button.rectangle()
    area = rect.mid_point()
    area.x -= 250
    area.y += 150
    win.click_input(
        coords=(area.x - win.rectangle().left, area.y - win.rectangle().top)
    )
    time.sleep(0.4)

    send_keys(text, with_spaces=True, with_newlines=True, pause=0.04)
    time.sleep(0.7)

    button = notes_toggle_button(win)
    assert button.window_text() == "View"
    button.click_input()  # Commits the text to the object and shows the rendered Markdown
    time.sleep(1.5)


def encode(frames_dir: Path, out_file: Path, ffmpeg: str):
    subprocess.run(
        [
            ffmpeg,
            "-y",
            "-loglevel",
            "error",
            "-framerate",
            str(FPS),
            "-i",
            str(frames_dir / "f%06d.jpg"),
            "-vf",
            "scale=1920:trunc(ih*1920/iw/2)*2,format=yuv420p",
            "-c:v",
            "libx264",
            "-crf",
            "23",
            "-movflags",
            "+faststart",
            str(out_file),
        ],
        check=True,
    )


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument(
        "--exe", required=True, help="Path to ResInsight.exe built with the notes dock"
    )
    parser.add_argument("--case", required=True, help="Eclipse case (.EGRID) to open")
    parser.add_argument("--out", default="notes_demo.mp4")
    parser.add_argument("--ffmpeg", default=shutil.which("ffmpeg") or "ffmpeg")
    parser.add_argument(
        "--object-a",
        default="TEST10K_FLT_LGR_NNC",
        help="Project tree text of the first object",
    )
    parser.add_argument(
        "--object-b",
        default="3D View: SOIL",
        help="Project tree text of the second object",
    )
    args = parser.parse_args()

    process = subprocess.Popen([args.exe, "--case", args.case])
    frames_dir = Path(tempfile.mkdtemp(prefix="notes_demo_"))
    recorder = None
    try:
        time.sleep(15)  # Wait for the application and the case to load
        app = Application(backend="uia").connect(process=process.pid, timeout=60)
        win = app.window(title_re="ResInsight.*")
        win.wait("visible", timeout=60)
        win.set_focus()
        time.sleep(1.0)

        rect = win.rectangle()
        region = {
            "left": rect.left,
            "top": rect.top,
            "width": rect.width(),
            "height": rect.height(),
        }
        recorder = Recorder(region, frames_dir)
        recorder.start()

        time.sleep(1.5)
        select_tree_item(win, args.object_a)
        type_note(win, NOTE_A)

        select_tree_item(win, args.object_b, pause=2.0)
        type_note(win, NOTE_B)

        # Switch between the two objects to show that each keeps its own notes
        for title in (args.object_a, args.object_b, args.object_a):
            select_tree_item(win, title, pause=2.2)
        time.sleep(1.5)
    finally:
        if recorder is not None:
            recorder.stop()
        process.kill()  # No save prompt: the project is intentionally discarded

    encode(frames_dir, Path(args.out), args.ffmpeg)
    shutil.rmtree(frames_dir, ignore_errors=True)
    print(f"Wrote {args.out}")


if __name__ == "__main__":
    main()
