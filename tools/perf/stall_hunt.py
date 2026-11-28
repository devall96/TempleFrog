"""Run TempleFrog's perf route many times, fast, and list game-step stalls.

    python tools/perf/stall_hunt.py [--exe build/TempleFrog.exe] [--runs 8] [--frames 3000]
                                    [--over-ms 25] [--uncapped] [--env NAME=VALUE ...]

Each run uses the same input trace as run_suite.ps1 (make_trace.py) and a fresh
scratch save, and dumps GBARECOMP_FRAME_PHASE. Printed per run: the game steps
(guest_us) over --over-ms, with their frame numbers. A stall at the same frame in
every run is the game or the runtime; one that moves or comes once is the PC
(check Get-WinEvent for Kernel-PnP / Device Management and Audio around its
wall-clock time). From Hyperbolic's tools/perf/stall_hunt.py. Runs stay muted.
"""
import argparse
import csv
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--exe", default=os.path.join("build", "TempleFrog.exe"))
    ap.add_argument("--runs", type=int, default=8)
    ap.add_argument("--frames", type=int, default=3000)
    ap.add_argument("--over-ms", type=float, default=25.0)
    ap.add_argument("--uncapped", action="store_true")
    ap.add_argument("--label", default="hunt")
    ap.add_argument("--env", action="append", default=[])
    ap.add_argument("--extra", action="append", default=[])
    a = ap.parse_args()

    exe = a.exe if os.path.isabs(a.exe) else os.path.join(ROOT, a.exe)
    out = os.path.join(ROOT, "captures", "perf", "stall", a.label)
    os.makedirs(out, exist_ok=True)
    trace = os.path.join(out, "trace.txt")
    subprocess.check_call([sys.executable, "-I", os.path.join(ROOT, "tools", "perf", "make_trace.py"),
                           trace, "--frames", str(a.frames)], stdout=subprocess.DEVNULL)
    stalls_total = 0
    for r in range(1, a.runs + 1):
        csv_path = os.path.join(out, "run%d.frames.csv" % r)
        save = os.path.join(out, "run%d.sav" % r)
        for p in (csv_path, save):
            if os.path.exists(p):
                os.remove(p)
        env = dict(os.environ)
        env["GBARECOMP_FRAME_PHASE"] = csv_path
        env["GBARECOMP_INPUT_REPLAY"] = trace
        env["GBARECOMP_DIAGNOSTICS"] = "0"
        env["TEMPLEFROG_NO_BOXART"] = "1"
        for kv in a.env:
            k, v = kv.split("=", 1)
            env[k] = v
        args = [exe, "--no-launcher", "--window", "--volume", "0", "--frames", str(a.frames),
                "--save-path", save] + a.extra
        if a.uncapped:
            args.append("--uncapped")
        args.append("game.toml")
        with open(os.path.join(out, "run%d.err.log" % r), "w") as err:
            subprocess.call(args, cwd=ROOT, env=env, stdout=subprocess.DEVNULL, stderr=err, timeout=600)
        if os.path.exists(save):
            os.remove(save)
        slow = []
        if os.path.exists(csv_path):
            with open(csv_path, newline="") as fh:
                for row in csv.DictReader(fh):
                    g = int(row["guest_us"]) / 1000.0
                    if g > a.over_ms:
                        slow.append((int(row["frame"]), round(g, 1)))
        stalls_total += len(slow)
        print("run %d: %d slow game steps %s" % (r, len(slow), slow[:8]), flush=True)
    print("total slow game steps: %d over %d runs" % (stalls_total, a.runs))


if __name__ == "__main__":
    main()
