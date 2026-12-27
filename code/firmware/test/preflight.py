"""Repeatable Mac checks. Never opens a USB port, uploads firmware or calls a voice service."""
import os
import subprocess
import sys
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
os.chdir(root)
envs = ["brick", "diagnostics", "face", "audio", "probe", "portal_check"]
failed = []


def check(name, *args, timeout=90):
    try:
        result = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                timeout=timeout, text=True)
        if result.returncode:
            raise RuntimeError(result.stdout[-900:])
    except (OSError, RuntimeError, subprocess.TimeoutExpired) as error:
        failed.append(name)
        print("FAIL", name, error, flush=True)
        return False
    print("PASS", name, flush=True)
    return True


check("board pins", sys.executable, "test/pins.py")
with tempfile.TemporaryDirectory() as temp:
    binary = Path(temp) / "gestures"
    if check("compile gestures", "c++", "-std=c++17", "-Iinclude", "test/gestures.cpp", "-o", binary):
        check("gestures", binary)

os.environ.setdefault("NODE_PATH", "/tmp/brick-web-check/node_modules")
check("mock browser", "node", "test/browser.cjs")
pio = Path.home() / ".platformio/penv/bin/pio"
page = Path("web/index.html").read_bytes()
partition = None
for env in envs:
    if not check(env, pio, "run", "-e", env, timeout=300):
        continue
    folder = Path(".pio/build") / env
    image = (folder / "firmware.bin").read_bytes()
    table = (folder / "partitions.bin").read_bytes()
    if partition is None:
        partition = table
    if not (0 < len(image) <= 0x640000 and table and table == partition
            and page and (page in image) == (env in ("brick", "diagnostics", "portal_check"))
            and (b"f face | a audio" in image) == (env == "diagnostics")):
        failed.append(env + " image")
        print("FAIL", env, "check size, partitions, UI and serial menu")
check("firmware scenarios", "sh", "test/host/run.sh")
print("FAILED " + ", ".join(failed) if failed else "PASS host preflight including image checks")
sys.exit(bool(failed))
