"""Run from Fogz/ (through briefs/rack-wave/heavy.py build, this PC is shared). Needs the SDK, Pillow, NumPy and Zig.
The panel plates in tools/chassis/ are baked art (tools/panel_paint.py, then Blender: tools/render_all.py); never baked here.
Order: parameter contract -> programs -> engine probe -> native build -> skin -> logo check -> native + arm32 + arm64 ->
host_sim -> preset report -> previews."""
import os, shutil, subprocess, sys
from pathlib import Path
root = Path(__file__).resolve().parents[1]
os.chdir(root)
sdk = Path(os.environ.get("MPC_SDK", root.parents[1])).resolve()
hand = Path(os.environ.get("GC_HANDBOOK", sdk / "plugins/GreasyCratez-Handbook"))
py = sys.executable


def run(*args, log=None):
    print(">", *args, flush=True)
    r = subprocess.run([str(a) for a in args], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    text = r.stdout.decode(errors="replace")
    print(text, flush=True)
    if log:
        Path("build/" + log).write_text(text, encoding="utf8")
    r.check_returncode()


ext = ".exe" if os.name == "nt" else ""
dll = "build/native/fogz." + ("dll" if ext else "so")
Path("build").mkdir(exist_ok=True)
run(py, "tools/panel.py")
run(py, "tools/bank.py")
shutil.rmtree(root / "skins", ignore_errors=True)
if "--no-probe" not in sys.argv:
    run(py, "tools/run_probe.py", log="probe.log")
run(py, sdk / "tools/build.py", root, "--target", "native", log="native.log")
run(py, "tools/make_skin.py", "build/params.json", "skins", "--preview", "docs/skin-preview", log="skin.log")
if (hand / "tools/logo_check.py").exists():
    run(py, hand / "tools/logo_check.py", root, log="logo.log")
run(py, sdk / "tools/build.py", root, log="sdk.log")
run(sdk / ".sdk-tools" / ("host_sim" + ext), dll, "test", "--wav", "build/test.wav", log="host.log")
report = sdk / ".sdk-tools" / ("preset_report_check" + ext)
if report.exists():
    run(report, dll, log="preset.log")
run(py, sdk / "tools/preview_ui.py", root, log="preview.log")
run(py, sdk / "tools/package.py", root, log="package.log")
print("Fogz: build and tests complete")
