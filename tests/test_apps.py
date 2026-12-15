#!/usr/bin/env python3
"""Exercise the shortcut reader with real files and the documented example."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as work:
    apps = Path(work)
    starter = ROOT / "docs/examples/Hello-Flip.sh"
    shutil.copyfile(starter, apps / starter.name)
    (apps / "B plain.sh").write_text("exit 0\n")
    (apps / "Z tool.SH").write_bytes(
        b"#!/bin/sh\r\n# flip-title: A first\r\n# flip-icon: tool\r\n"
        b"# root=true\r\n# flip-description: Look at the system\r\nexit 0\n"
    )
    bundle = ROOT / "docs/examples/Hello Folder"
    shutil.copytree(bundle, apps / bundle.name)
    (apps / "B plain.txt").symlink_to(bundle / "help.txt")
    (apps / "linked-folder").symlink_to(bundle, target_is_directory=True)
    (apps / "linked-launch").mkdir()
    (apps / "linked-launch/launch.sh").symlink_to(starter)
    (apps / "pipe-entry").mkdir()
    os.mkfifo(apps / "pipe-entry/launch.sh")
    (apps / "Z embedded.sh").write_text("exit 0\n# flip-title: Ignore me\n")
    (apps / "link.sh").symlink_to("B plain.sh")
    (apps / "folder.sh").mkdir()
    (apps / "not-installed.sh.txt").touch()
    (apps / ".hidden.sh").touch()
    os.mkfifo(apps / "pipe.sh")
    subprocess.run([*sys.argv[1:], str(apps)], check=True, timeout=10)
    result = subprocess.run(["sh", apps / starter.name], capture_output=True,
                            text=True, check=True, timeout=8)
    assert result.stdout.strip() == "Hello from Flip!"
    run_bundle = subprocess.run(["sh", "launch.sh"], cwd=apps / bundle.name,
                                capture_output=True, text=True, check=True, timeout=8)
    assert run_bundle.stdout.strip() == "Hello from an app folder!"
    print("PASS: both documented apps run; folder example finds a relative resource")
