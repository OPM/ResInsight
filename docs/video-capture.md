# Capturing a video of ResInsight

Short demo videos make a pull request easier to review. The script `scripts/tools/capture_notes_demo.py` records the real
ResInsight GUI on Windows while it is driven by UI Automation, so the recording is repeatable and no manual mouse work is needed.
It is written for the Notes dock (add notes to two objects, then switch between them) and is a template for other GUI demos.

## How it works

1. Starts `ResInsight.exe --case <case.EGRID>` and waits for the case to load.
2. Connects to the main window with [pywinauto](https://pywinauto.readthedocs.io/) (UI Automation backend).
3. Grabs the window rectangle at 10 fps with [mss](https://python-mss.readthedocs.io/) and stores the frames as JPEG files in a
   temporary folder. Dropped frames are filled by repeating the previous frame, so the video keeps real-time speed.
4. Selects project tree items by title and types text with `send_keys`.
5. Kills ResInsight (no save prompt, the project is discarded), encodes the frames to MP4 with ffmpeg and deletes the frames.

## Prerequisites

- Windows with an unlocked, interactive desktop. When the session is locked or disconnected (for example a minimised RDP
  session), mouse input and screen capture fail with "access denied".
- A ResInsight build that contains the feature to demonstrate.
- Python with the packages `pywinauto`, `mss` and `pillow`:

  ```
  pip install pywinauto mss pillow
  ```

- `ffmpeg` with `libx264` on `PATH`, or passed with `--ffmpeg`.
- For the Notes demo: the **Notes** dock must be visible in the saved window layout. Start ResInsight once, enable
  Windows > Notes, and close it normally so the layout is stored.
- Reduce the window to a moderate size before recording. The frames are scaled to 1920 pixels wide, and small videos are easier to
  attach to a pull request.

## Running

```
python scripts/tools/capture_notes_demo.py ^
  --exe <build>\ResInsight.exe ^
  --case <path>\NORNE_ATW2013.EGRID ^
  --object-a NORNE_ATW2013 ^
  --object-b "3D View" ^
  --out notes_demo.mp4
```

| Option | Meaning |
| --- | --- |
| `--exe` | `ResInsight.exe` to launch |
| `--case` | Eclipse case opened with `--case` |
| `--object-a`, `--object-b` | Text of two project tree items that receive notes. The match is a prefix match on the tree item title. |
| `--out` | Output MP4 file |
| `--ffmpeg` | Path to ffmpeg if it is not on `PATH` |

Do not touch the mouse or keyboard while the script runs (about 35 seconds). Afterwards, play the file or extract a few frames to check
the result, for example `ffmpeg -i notes_demo.mp4 -ss 10 -vframes 1 frame.png`.

## Adapting the script to another feature

- Replace the `NOTE_A` / `NOTE_B` texts and the body of `type_note()` with the steps to show.
- Use `find_tree_item(win, title)` / `select_tree_item(win, title)` to select project tree items.
- Inspect what UI Automation exposes with `win.print_control_identifiers()` before relying on a control. Some Qt widgets, for
  example the Notes text area, are not exposed as edit controls. The script clicks at an offset from a nearby button instead.
- Keep `time.sleep()` pauses after each action, so the viewer has time to see the result.

## Tips and pitfalls

- An old ffmpeg may not support `-hide_banner`, `gdigrab` or `scale=1920:-2`. The script uses `scale=1920:trunc(ih*1920/iw/2)*2`, which
  works with old and new versions.
- Newer versions of `mss` expose `mss.MSS` instead of `mss.mss`. The script handles both.
- If ResInsight is slow to start, increase the initial `time.sleep(15)` in `main()`.
- Keep the video short (under a minute) and below the GitHub attachment size limit.

## Attaching the video to a pull request

With GitHub CLI 2.99 or later:

```
gh pr edit <number> --repo OPM/ResInsight --attach notes_demo.mp4
```

GitHub renders a video player only when the asset URL is alone on its own line in the description, so do not wrap it in image
markdown. Read the body back with `gh pr view <number> --json body -q .body` to check the result.
