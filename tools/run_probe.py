"""Builds tests/probe.cpp and runs its parts.   python tools/run_probe.py [--no-build] [part ...]"""
import os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
root = Path(__file__).resolve().parents[1]; os.chdir(root)
sdk = Path(os.environ.get("MPC_SDK", root.parents[1])).resolve(); sys.path.insert(0, str(sdk / "tools"))
from build import find_zig
exe = root / "build" / ("probe" + (".exe" if os.name == "nt" else ""))
(root / "build/demos").mkdir(parents=True, exist_ok=True)
if "--no-build" not in sys.argv:
    subprocess.check_call([*find_zig(), "c++", "-std=c++17", "-O2", "-Wall", "-Wextra", "-I" + str(sdk / "framework"), "-o", str(exe), "tests/probe.cpp"])
parts = [a for a in sys.argv[1:] if a != "--no-build"]
jobs = [[p] for p in parts] if parts else [["seam"], ["speed"], ["still"], ["stretch"], ["pitch"], ["beat"], ["null"], ["fuzz"], ["bent"], ["dice"], ["wet"], ["demos"], ["programs"]]
def one(j):
    r = subprocess.run([str(exe), *j], stdout=subprocess.PIPE, stderr=subprocess.STDOUT); return r.returncode, r.stdout.decode(errors="replace")
bad = 0
with ThreadPoolExecutor(3) as pool:
    for code, text in pool.map(one, jobs): print(text, end="", flush=True); bad |= code != 0
if not parts:                                       # timing alone, with nothing else of ours running
    code, text = one(["cpu"]); print(text, end=""); bad |= code != 0
sys.exit(1 if bad else 0)
