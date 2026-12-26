# SPDX-License-Identifier: GPL-3.0-or-later
"""Exercise real separate processes, independently encoding wire v1."""
import argparse
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import time

FIELDS = struct.Struct("<4sHBBHHHHQQiiiI")
SESSION = 9223372036854775813  # unsigned across Java's signed long boundary

def frame(kind, tick, xyz=(0, 0, 0, 0)):
    return FIELDS.pack(b"MKWB", 1, kind, 0, 1, 20, 1, 0, SESSION, tick, *xyz)

def publish(directory, data):
    stage = directory / "client.frame.stage"
    stage.mkdir()
    temp = stage / "frame"
    try:
        with temp.open("xb") as handle:
            handle.write(data)
        os.link(temp, directory / "client.frame")
    finally:
        temp.unlink()
        stage.rmdir()

def wait_path(path, process, deadline):
    while not path.exists():
        if process.poll() is not None:
            raise RuntimeError(f"Host exited: {process.returncode}")
        if time.monotonic() >= deadline:
            raise TimeoutError(str(path))
        time.sleep(0.005)

def receive(directory, process, deadline):
    path = directory / "host.frame"
    wait_path(path, process, deadline)
    with path.open("rb") as handle:
        data = handle.read(49)
    path.unlink()
    return data

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("host")
    parser.add_argument("--java")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="mk-mailbox-cross-") as root:
        directory = Path(root) / f"mk-world-{SESSION}"
        proc = subprocess.Popen([args.host, "--host", root, str(SESSION)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        try:
            deadline = time.monotonic() + 15
            wait_path(directory, proc, deadline)
            if args.java:
                source = Path(__file__).resolve().parents[1] / "adapters/WorldMailboxClient.java"
                java = subprocess.run([args.java, str(source), "--fixture", str(directory), str(SESSION)],
                                      capture_output=True, text=True, timeout=16)
                print(java.stdout, end="")
                if java.returncode != 0:
                    raise RuntimeError(java.stderr)
            else:
                publish(directory, frame(1, 0))
                if receive(directory, proc, deadline) != frame(2, 0):
                    raise RuntimeError("Incorrect Welcome")
                for tick, xyz in [(1, (1250, -2000, 3500, 3)), (2, (-7, 8, 9, 2))]:
                    if receive(directory, proc, deadline) != frame(3, tick):
                        raise RuntimeError("Incorrect Request")
                    publish(directory, frame(4, tick, xyz))
            result, _ = proc.communicate(timeout=4)
            print(result, end="")
            if proc.returncode != 0:
                raise RuntimeError("Host failed")
        finally:
            if proc.poll() is None:
                proc.kill()
                proc.communicate()
if __name__ == "__main__":
    main()
