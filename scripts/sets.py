"""The two implementation sets (shared by all Python helper scripts).

  baseline   dayNN/            idiomatic solutions (default)
  optimized  optimized/dayNN/  maximum run-time optimisation

The set is chosen by a leading `--optimized` / `-O` command-line argument (removed from sys.argv by `init()`)
or by the environment variable AOC_SET=optimized (the shell scripts export it)."""
import os, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SET = os.environ.get("AOC_SET", "baseline")


def init():
    """Consume a --optimized/-O flag from sys.argv and return the active set name."""
    global SET
    for flag in ("--optimized", "-O"):
        if flag in sys.argv[1:]:
            sys.argv.remove(flag)
            SET = "optimized"
    os.environ["AOC_SET"] = SET
    return SET


def base(set_name=None):
    """Directory that contains the dayNN folders of a set."""
    return os.path.join(ROOT, "optimized") if (set_name or SET) == "optimized" else ROOT


def day_dir(nn, set_name=None):
    return os.path.join(base(set_name), f"day{int(nn):02d}")


def bin_dir(nn, set_name=None):
    sub = ("optimized",) if (set_name or SET) == "optimized" else ()
    return os.path.join(ROOT, ".bin", *sub, f"day{int(nn):02d}")


def results_path(nn, set_name=None):
    return os.path.join(day_dir(nn, set_name), "bench", "results.json")
