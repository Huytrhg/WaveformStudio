"""Run the same exact binaries multiple times; a failed setup is never a reproduction."""
import argparse
import os
from pathlib import Path
import re
import subprocess
import sys

p = argparse.ArgumentParser()
p.add_argument("--build", required=True)
p.add_argument("--logs", required=True)
p.add_argument("--mode", choices=("stock", "baseline", "patched"), required=True)
p.add_argument("--repeats", type=int, default=3)
a = p.parse_args()
build, logs = Path(a.build).resolve(), Path(a.logs).resolve()
logs.mkdir(parents=True, exist_ok=True)
env = dict(os.environ, QT_QPA_PLATFORM="offscreen")
if env.get("QT_NO_CPU_FEATURE") or env.get("WFS_BOKEH_DIAG_MASK_AVX2"):
    sys.exit("Unexpected CPU mask; refusing invalid normal-dispatch experiment")
if a.repeats < 3:
    sys.exit("At least three independent processes required")

def run(name, repeat):
    exe = build / (name + (".exe" if os.name == "nt" else ""))
    result = subprocess.run([str(exe)], env=env, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True, errors="replace", timeout=240)
    (logs / f"{name}-{repeat}.txt").write_text(result.stdout, encoding="utf-8")
    print(f"WFS-B6 {a.mode} {name} run={repeat} rc={result.returncode}", flush=True)
    print(result.stdout, flush=True)
    if name != "rounding_oracle" and " avx2=1" not in result.stdout:
        raise RuntimeError(f"{name}: AVX2 not verified")
    if result.returncode not in (0, 1):
        raise RuntimeError(f"{name}: invalid setup or crash ({result.returncode})")
    if name == "raster_alignment":
        m = re.search(r"WFS-B6 raster cases=10240 mismatches=(\d+) changed=(\d+)", result.stdout)
        if not m or not int(m[2]) or bool(int(m[1])) != bool(result.returncode):
            raise RuntimeError("Invalid raster result")
    if name == "bokeh_exact":
        m = re.search(r"WFS-B3 exact failures=(\d+)", result.stdout)
        if not m or bool(int(m[1])) != bool(result.returncode):
            raise RuntimeError("Invalid Bokeh result")
    return result.returncode

# Verify Qt's active AVX2 first, before running the AVX2-compiled oracle.
raster, bokeh = [], []
for n in range(1, a.repeats + 1):
    raster.append(run("raster_alignment", n))
    bokeh.append(run("bokeh_exact", n))
oracle = run("rounding_oracle", 1)
print(f"WFS-B6 summary mode={a.mode} raster={raster} bokeh={bokeh} oracle={oracle}", flush=True)
if oracle:
    sys.exit(1)
if a.mode == "baseline":
    # A/B baseline is deliberately expected to reproduce; don't mistake the
    # expected-red test for a passing production gate. Bokeh may be intermittent.
    if not all(raster):
        sys.exit("Baseline minimal repro not stable; A/B cannot qualify")
else:
    if any(raster) or any(bokeh):
        sys.exit(1)
