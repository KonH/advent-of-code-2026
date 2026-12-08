#!/usr/bin/env python3
"""Peak memory (maximum resident set size) of the whole process, per implementation.

Usage: peakmem.py [--optimized] <NN> [runs]   (default 21 runs per variant)
Runs every variant's binary on inputs/dayNN.txt `runs` times as a fresh process and records the child's
ru_maxrss as reported by wait4(2) (kernel-tracked high-water mark of resident memory: runtime, heap,
code pages, stacks). The median is stored in <bin dir>/peakmem.json as {variant: {"median_kb":.., "min_kb":.., "max_kb":.., "runs":..}}.
No external `time` binary is needed: a tiny static launcher (scripts/maxrss.c, compiled on first use
into .bin/maxrss) does fork+exec+wait4, because the kernel folds the *launcher's* pre-exec memory into
the child's ru_maxrss and a Python launcher would add ~10 MB to every number.
"""
import json, os, statistics, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sets
sets.init()
root = sets.ROOT
d = sys.argv[1]
runs = int(sys.argv[2]) if len(sys.argv) > 2 else 21
out = sets.bin_dir(d)
inp = os.path.join(root, "inputs", f"day{d}.txt")
names = subprocess.run(["bash", "-c", f'source "{root}/scripts/common.sh"; day_variants {int(d)}'],
                       capture_output=True, text=True, check=True).stdout.split()
helper = os.path.join(root, ".bin", "maxrss")
src = os.path.join(root, "scripts", "maxrss.c")
if not os.path.exists(helper) or os.path.getmtime(helper) < os.path.getmtime(src):
    os.makedirs(os.path.dirname(helper), exist_ok=True)
    subprocess.run(["gcc", "-O2", "-static", "-o", helper, src], check=True)
env = dict(os.environ, DOTNET_ROOT=os.path.expanduser("~/.dotnet"))
res = {}
for v in names:
    exe = os.path.join(out, v, f"day{d}")
    kb = []
    for _ in range(runs):
        r = subprocess.run([helper, exe, inp], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
        assert r.returncode == 0, f"{v} failed: {r.stderr}"
        kb.append(int(r.stderr.strip().splitlines()[-1].split("=")[1]))
    res[v] = {"median_kb": int(statistics.median(kb)), "min_kb": min(kb), "max_kb": max(kb), "runs": runs}
    print(f"peakmem {v}: median {res[v]['median_kb'] / 1024:.2f} MB (min {min(kb) / 1024:.2f}, max {max(kb) / 1024:.2f}, {runs} runs)")
json.dump(res, open(os.path.join(out, "peakmem.json"), "w"), indent=2)
