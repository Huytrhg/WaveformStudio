"""Strict exactness and predeclared hosted-performance screening."""
import json
import re
import statistics
import sys
from pathlib import Path

root = Path(sys.argv[1])
def parse(mode):
    log = (root / mode / "benchmark.txt").read_text(encoding="utf-8")
    assert "WFS-B6B benchmark PASS" in log and "runtime-identity=1 media=0" in log
    f = re.findall(r"WFS-B6B fixtures ([a-f0-9]{64}) ([a-f0-9]{64}) ([a-f0-9]{64})", log)
    assert len(f) == 1
    over = re.findall(r"WFS-B6B sourceover repeat=(\d+) ms=([\d.eE+-]+) sha=([a-f0-9]{64})", log)
    exp = re.findall(r"WFS-B6B export repeat=(\d+) wallMs=([\d.eE+-]+) sha=([a-f0-9]{64})", log)
    assert [int(r[0]) for r in over] == list(range(6))
    assert [int(r[0]) for r in exp] == list(range(6))
    # The success helper prints the production profile once per export.
    profiles = re.findall(r"(?m)^Mean per frame: decode/read [\d.]+ ms \| FFT/read [\d.]+ ms \| compose ([\d.]+) ms \| encoder pipe [\d.]+ ms", log)
    renders = re.findall(r"(?m)^Render/encode: ([\d.]+) s \| Finalize/verify:", log)
    assert len(profiles) == len(renders) == 6
    assert len(set(r[2] for r in over)) == len(set(r[2] for r in exp)) == 1
    integ = (root / mode / "worker.txt").read_text(encoding="utf-8")
    hashes = re.findall(r"WFS-FINAL success run=(?:1|2|5) .*?sha256=([a-f0-9]{64})", integ)
    assert len(hashes) == 3 and len(set(hashes)) == 1
    assert "PASS WFS-FINAL actual worker:" in integ
    vals = {"sourceover_ms": [float(r[1]) for r in over[1:]],
            "export_wall_ms": [float(r[1]) for r in exp[1:]],
            "compose_ms": [float(x) for x in profiles[1:]],
            "render_encode_s": [float(x) for x in renders[1:]]}
    assert all(x > 0 for a in vals.values() for x in a)
    return {"fixtures": f[0], "sourceover_sha": over[0][2],
            "export_sha": exp[0][2], "worker_sha": hashes[0], "samples": vals}

a, b = parse("baseline"), parse("patched")
report = {"baseline": a, "patched": b, "exact": {}, "performance": {},
          "screening_limit_percent": 10, "max_spread_percent": 25}
for k in ("fixtures", "sourceover_sha", "export_sha", "worker_sha"):
    report["exact"][k] = a[k] == b[k]
for k, av in a["samples"].items():
    bv = b["samples"][k]
    am, bm = statistics.median(av), statistics.median(bv)
    delta = (bm/am-1)*100
    spread = max((max(av)-min(av))/am, (max(bv)-min(bv))/bm)*100
    report["performance"][k] = {"baseline_median":am, "patched_median":bm,
        "change_percent":delta, "spread_percent":spread,
        "qualified":delta<=10 and spread<=25}
report["passed"] = all(report["exact"].values()) and all(v["qualified"] for v in report["performance"].values())
(root / "comparison.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
print(json.dumps(report, indent=2))
if not report["passed"]:
    sys.exit("B6b exact/performance screen failed or noisy; not qualified")
