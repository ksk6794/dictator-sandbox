"""Compares the metrics of two sets of runs key for key (AQ-5): every scenario's metrics.json under one folder against the same
scenario's under the other. A key one has and the other lacks, a value of another type, a number or a text that differs: each is a
difference, with its path. The machine's own times are left out (what was timed while the processor was shared): a path any part of
which is in IGNORED_KEYS, or that ends in "_ms" or one of TIMED_SUFFIXES.

    python Tools/python/metrics_diff.py <folder A> <folder B> [--out <file.json>] [--show 40]

A folder is a baseline's "scenarios" folder (Saved/Baselines/<name>/scenarios) or Saved/Scenarios: one sub-folder a scenario with
its metrics.json. Exit 0 when nothing of A differs or is missing from B (B may hold more), 1 when something does, 2 on an error.
"""

import argparse
import json
import math
import os
import sys

IGNORED_KEYS = {"performance", "game_ms", "timing", "wall_s", "ran_at", "started_at", "seconds", "elapsed_real_s", "real_s",
                "process", "renderer", "xr"}
TIMED_SUFFIXES = ("_ms", "_ms_mean", "_ms_max", "_real_s")


def ignored(path):
    for part in path:
        if isinstance(part, str) and (part in IGNORED_KEYS or part.endswith(TIMED_SUFFIXES)):
            return True
    return False


def same_number(a, b):
    if isinstance(a, float) and isinstance(b, float) and math.isnan(a) and math.isnan(b):
        return True
    return a == b


def walk(a, b, path, out):
    if ignored(path):
        return
    if isinstance(a, dict) and isinstance(b, dict):
        for key in a.keys() | b.keys():
            sub = path + [key]
            if ignored(sub):
                continue
            if key not in a:
                out.append((sub, "only in B", None, b[key]))
            elif key not in b:
                out.append((sub, "only in A", a[key], None))
            else:
                walk(a[key], b[key], sub, out)
        return
    if isinstance(a, list) and isinstance(b, list) and path and path[-1] == "checks":
        # The checks by their names: a check of a time is the machine's (max_physics_step_mean_ms).
        walk({c.get("name"): c for c in a if isinstance(c, dict)}, {c.get("name"): c for c in b if isinstance(c, dict)}, path, out)
        return
    if isinstance(a, list) and isinstance(b, list):
        if len(a) != len(b):
            out.append((path, "lengths %d and %d" % (len(a), len(b)), None, None))
        for index in range(min(len(a), len(b))):
            walk(a[index], b[index], path + [index], out)
        return
    numbers = (int, float)
    if isinstance(a, bool) or isinstance(b, bool) or not (isinstance(a, numbers) and isinstance(b, numbers)):
        if type(a) is not type(b) or a != b:
            out.append((path, "differs", a, b))
        return
    if not same_number(a, b):
        out.append((path, "differs", a, b))


def short(value):
    text = json.dumps(value)
    return text if len(text) <= 60 else text[:57] + "..."


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("a")
    parser.add_argument("b")
    parser.add_argument("--out")
    parser.add_argument("--show", type=int, default=40)
    args = parser.parse_args()
    for folder in (args.a, args.b):
        if not os.path.isdir(folder):
            print("METRICS DIFF ERROR: no folder %s" % folder)
            return 2
    names_a = {n for n in os.listdir(args.a) if os.path.isfile(os.path.join(args.a, n, "metrics.json"))}
    names_b = {n for n in os.listdir(args.b) if os.path.isfile(os.path.join(args.b, n, "metrics.json"))}
    common = sorted(names_a & names_b)
    report = {"a": args.a, "b": args.b, "compared": len(common), "only_a": sorted(names_a - names_b),
              "only_b": sorted(names_b - names_a), "scenarios": {}}
    total = 0
    by_path = {}
    for name in common:
        with open(os.path.join(args.a, name, "metrics.json"), encoding="utf-8-sig") as f:
            ma = json.load(f)
        with open(os.path.join(args.b, name, "metrics.json"), encoding="utf-8-sig") as f:
            mb = json.load(f)
        diffs = []
        walk(ma, mb, [], diffs)
        if diffs:
            total += len(diffs)
            report["scenarios"][name] = [{"path": ".".join(str(p) for p in d[0]), "what": d[1], "a": d[2], "b": d[3]} for d in diffs]
            for d in diffs:
                key = ".".join("#" if isinstance(p, int) else p for p in d[0])
                by_path[key] = by_path.get(key, 0) + 1
    report["paths"] = dict(sorted(by_path.items(), key=lambda item: -item[1]))
    if args.out:
        with open(args.out, "w", encoding="utf-8") as f:
            json.dump(report, f, indent=1)
    differing = len(report["scenarios"])
    if differing == 0 and not report["only_a"]:
        # (B may hold more: Saved/Scenarios keeps every scenario any tool ran.)
        print("METRICS DIFF SAME: %d scenario(s) of A, every key and value the same in B (the machine's times left out; %d only in B)" %
              (len(common), len(report["only_b"])))
        return 0
    print("METRICS DIFF: %d of %d scenario(s) differ, %d difference(s); %d only in A, %d only in B" %
          (differing, len(common), total, len(report["only_a"]), len(report["only_b"])))
    shown = 0
    for path, count in report["paths"].items():
        if shown >= args.show:
            break
        print("  %5d  %s" % (count, path))
        shown += 1
    first = next(iter(report["scenarios"].items()), None)
    if first:
        print("  e.g. %s:" % first[0])
        for d in first[1][:5]:
            print("    %s: %s (%s -> %s)" % (d["path"], d["what"], short(d["a"]), short(d["b"])))
    return 1


if __name__ == "__main__":
    sys.exit(main())
