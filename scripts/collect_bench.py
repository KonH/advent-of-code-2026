#!/usr/bin/env python3
"""Merge hyperfine + in-process timings into dayNN/bench/results.json. Usage: collect_bench.py [--optimized] <NN> <iters>"""
import json, os, platform, re, subprocess, sys, datetime
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sets
sets.init()
root = sets.ROOT
d, iters = sys.argv[1], int(sys.argv[2])
out = sets.bin_dir(d)

def sh(cmd):
    try: return subprocess.run(cmd, shell=True, capture_output=True, text=True).stdout.strip()
    except Exception: return ""

cpu = re.search(r"Model name:\s*(.*)", sh("lscpu")) 
machine = {
    "cpu": cpu.group(1).strip() if cpu else platform.processor(),
    "cores": os.cpu_count(),
    "kernel": platform.release(),
    "os": sh(". /etc/os-release && echo $PRETTY_NAME"),
    "dotnet": sh("dotnet --version"),
    "dotnet_jit_runtime": sh("dotnet --list-runtimes | grep NETCore.App | tail -1"),
    "gxx": sh("g++ --version | head -1"),
    "go": sh("go version"),
    "rustc": sh("rustc --version"),
    "python": sh("python3 --version"),
    "ghc": sh("ghc --numeric-version"),
    "hyperfine": sh("hyperfine --version"),
}
hf = json.load(open(os.path.join(out, "hyperfine.json")))
langs = {}
for r in hf["results"]:
    langs[r["command"]] = {"process_ms": {k: r[k] * 1000 for k in ("mean", "stddev", "median", "min", "max")},
                           "process_runs": len(r["times"])}
for lang in langs:
    line = open(os.path.join(out, f"inproc-{lang}.txt")).read()
    kv = dict(re.findall(r"(\w+)=(\d+)", line))
    langs[lang]["inproc_ns"] = {k: int(kv[f"{k}_ns"]) for k in ("parse", "part1", "part2")}
    langs[lang]["inproc_iterations"] = int(kv["iters"])  # may be below the requested count (10 s budget)
pm = os.path.join(out, "peakmem.json")
if os.path.exists(pm):
    for lang, v in json.load(open(pm)).items():
        if lang in langs: langs[lang]["peak_rss_kb"] = v
res = {"day": int(d), "set": sets.SET, "date": datetime.datetime.now().astimezone().isoformat(timespec="seconds"),
       "inproc_iterations": iters, "machine": machine, "languages": langs}
path = sets.results_path(d)
json.dump(res, open(path, "w"), indent=2); open(path, "a").write("\n")
print("wrote", path)
