"""Bakes every page's plate with Blender, one at a time, through the shared queue (other builders run on this PC).

    python tools/panel_paint.py && python tools/render_all.py [--draft] [PAGE ...]
"""
import glob, os, pathlib, shutil, subprocess, sys
here = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(here))
import panel_geom as G

found = sorted(glob.glob(r"C:\Program Files\Blender Foundation\*\blender.exe"))
BLENDER = os.environ.get("BLENDER") or (found[-1] if found else shutil.which("blender"))
HEAVY = here.parents[2] / "briefs/rack-wave/heavy.py"
draft = [a for a in sys.argv[1:] if a == "--draft"]
pages = [a for a in sys.argv[1:] if a != "--draft"] or G.PAGES + ["keys"]
failed = 0
for page in pages:
    cmd = ([sys.executable, str(HEAVY), "blender"] if HEAVY.exists() else []) + [BLENDER, "-b", "-P", str(here / "render_plates.py"), "--", "--page", page] + draft
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    text = r.stdout.decode(errors="replace")
    bad = r.returncode or "Traceback" in text
    failed |= bool(bad)
    print("%s: %s" % (page, "FAILED\n" + text[-2500:] if bad else "baked"), flush=True)
sys.exit(1 if failed else 0)
