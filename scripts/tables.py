# tables.py -- turn bench_queue CSV files into markdown tables for the post.
#
# Usage: python3 -I scripts/tables.py results/*.csv --by {mix|n}
#            --payload {int64|array|string|string-move} [--machine-label LABEL]
#            [--variants A,B,...]   (columns; default: the five Part 3 queues)
#
#   --by mix  one table per payload size: rows = thread mix, columns = variants
#   --by n    one table per thread mix:   rows = payload size, columns = variants
# Cells are median ns/item, the fastest in each row in bold; a cell that did not produce a
# time shows its status (FAIL, TIMEOUT, CRASH(<exit status>)), and an unmeasured one is
# blank. The same cell appearing in two files with different values is an error, and each
# table names the files its cells came from.

import argparse
import csv
import math
import os
import sys

VARIANTS = ["MutexQueue", "MutexLinkedQueue", "TwoLockQueue",
            "TwoLockQueueDeferred", "LockFreeRing1024"]
MIXES = [(1, 1), (2, 2), (4, 4), (8, 8), (16, 16), (1, 8), (8, 1), (1, 15), (15, 1)]


def load(paths, payload):
    want = {"string-move": ("string", "move"), "string": ("string", "copy")}.get(
        payload, (payload, "copy"))
    cells, source = {}, {}
    for path in paths:
        with open(path, newline="") as f:
            for r in csv.DictReader(f):
                if (r["payload"], r["push"]) != want:
                    continue
                key = (int(r["n"]), (int(r["producers"]), int(r["consumers"])), r["variant"])
                ok = r["status"] == "OK" and not math.isnan(float(r["median_ns"]))
                value = float(r["median_ns"]) if ok else r["status"]
                if key in cells and cells[key] != value:
                    sys.exit(f"tables.py: {key[2]} n={key[0]} {mix_label(key[1])} is "
                             f"{cells[key]} in {source[key]} but {value} in {path}")
                cells[key], source[key] = value, path
    return cells, source


def mix_label(m):
    return f"{m[0]}P x {m[1]}C"


MISSING = object()   # cell not measured (e.g. skipped on ARM), as opposed to a failed one


def row(label, values):
    good = [v for v in values if isinstance(v, float)]
    best = min(good) if good else None
    out = []
    for v in values:
        if v is MISSING:
            out.append("")
        elif isinstance(v, str):
            out.append(v)            # FAIL, TIMEOUT or CRASH(<exit status>)
        elif v == best:
            out.append(f"**{v:.1f}**")
        else:
            out.append(f"{v:.1f}")
    return "| " + " | ".join([label] + out) + " |"


def table(title, first_col, rows, sources, variants):
    lines = [f"**{title}**", "",
             "| " + " | ".join([first_col] + variants) + " |",
             "|" + "---|" * (len(variants) + 1)]
    lines += rows
    lines += ["", "Source: " + ", ".join(sorted({os.path.basename(p) for p in sources}))]
    return "\n".join(lines) + "\n"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("csv", nargs="+")
    ap.add_argument("--by", choices=["mix", "n"], required=True)
    ap.add_argument("--payload", choices=["int64", "array", "string", "string-move"], required=True)
    ap.add_argument("--machine-label", default="")
    ap.add_argument("--variants", default=",".join(VARIANTS))
    a = ap.parse_args()

    cells, source = load(a.csv, a.payload)
    variants = a.variants.split(",")
    sizes = sorted({k[0] for k in cells})
    mixes = [m for m in MIXES if any(k[1] == m for k in cells)]
    prefix = f"{a.machine_label}, " if a.machine_label else ""
    what = a.payload

    out = []
    if a.by == "mix":
        for n in sizes:
            rows = [row(mix_label(m), [cells.get((n, m, v), MISSING) for v in variants])
                    for m in mixes if any((n, m, v) in cells for v in variants)]
            srcs = [p for k, p in source.items() if k[0] == n]
            out.append(table(f"{prefix}{what}, n = {n} bytes (ns/item, median)", "Mix", rows, srcs, variants))
    else:
        for m in mixes:
            rows = [row(str(n), [cells.get((n, m, v), MISSING) for v in variants])
                    for n in sizes if any((n, m, v) in cells for v in variants)]
            srcs = [p for k, p in source.items() if k[1] == m]
            out.append(table(f"{prefix}{what}, {mix_label(m)} (ns/item, median)", "n (bytes)", rows, srcs, variants))
    sys.stdout.write("\n".join(out))


if __name__ == "__main__":
    main()
