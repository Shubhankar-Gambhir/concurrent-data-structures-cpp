# tables.py -- turn bench_queue CSV files into markdown tables for the post.
#
# Usage: python3 -I scripts/tables.py results/*.csv --by {mix|n}
#            [--payload {int64|array|string|string-move}] [--machine-label LABEL]
#
#   --by mix  one table per payload size: rows = thread mix, columns = variants
#   --by n    one table per thread mix:   rows = payload size, columns = variants
# Cells are median ns/item, the fastest in each row in bold; failed cells read FAIL.

import argparse
import csv
import math
import sys

VARIANTS = ["MutexQueue", "MutexLinkedQueue", "TwoLockQueue",
            "TwoLockQueueDeferred", "LockFreeRing1024"]
MIXES = [(1, 1), (2, 2), (4, 4), (8, 8), (16, 16), (1, 8), (8, 1), (1, 15), (15, 1)]


def load(paths, payload):
    want = {"string-move": ("string", "move"), "string": ("string", "copy")}.get(
        payload, (payload, "copy"))
    cells = {}
    for path in paths:
        with open(path, newline="") as f:
            for r in csv.DictReader(f):
                if payload and (r["payload"], r["push"]) != want:
                    continue
                key = (int(r["n"]), (int(r["producers"]), int(r["consumers"])), r["variant"])
                ok = r["status"] == "OK" and not math.isnan(float(r["median_ns"]))
                cells[key] = float(r["median_ns"]) if ok else (TIMEOUT if r["status"] == "TIMEOUT" else None)
    return cells


def mix_label(m):
    return f"{m[0]}P x {m[1]}C"


MISSING = object()   # cell not measured (e.g. skipped on ARM), as opposed to FAIL
TIMEOUT = object()   # run_part3.sh killed the cell after CELL_TIMEOUT seconds


def row(label, values):
    good = [v for v in values if isinstance(v, float)]
    best = min(good) if good else None
    out = []
    for v in values:
        if v is MISSING:
            out.append("")
        elif v is TIMEOUT:
            out.append("TIMEOUT")
        elif v is None:
            out.append("FAIL")
        elif v == best:
            out.append(f"**{v:.1f}**")
        else:
            out.append(f"{v:.1f}")
    return "| " + " | ".join([label] + out) + " |"


def table(title, first_col, rows):
    lines = [f"**{title}**", "",
             "| " + " | ".join([first_col] + VARIANTS) + " |",
             "|" + "---|" * (len(VARIANTS) + 1)]
    lines += rows
    return "\n".join(lines) + "\n"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("csv", nargs="+")
    ap.add_argument("--by", choices=["mix", "n"], required=True)
    ap.add_argument("--payload", choices=["int64", "array", "string", "string-move"])
    ap.add_argument("--machine-label", default="")
    a = ap.parse_args()

    cells = load(a.csv, a.payload)
    sizes = sorted({k[0] for k in cells})
    mixes = [m for m in MIXES if any(k[1] == m for k in cells)]
    prefix = f"{a.machine_label}, " if a.machine_label else ""
    what = a.payload or "all payloads"

    out = []
    if a.by == "mix":
        for n in sizes:
            rows = [row(mix_label(m), [cells.get((n, m, v), MISSING) for v in VARIANTS])
                    for m in mixes if any((n, m, v) in cells for v in VARIANTS)]
            out.append(table(f"{prefix}{what}, n = {n} bytes (ns/item, median)", "Mix", rows))
    else:
        for m in mixes:
            rows = [row(str(n), [cells.get((n, m, v), MISSING) for v in VARIANTS])
                    for n in sizes if any((n, m, v) in cells for v in VARIANTS)]
            out.append(table(f"{prefix}{what}, {mix_label(m)} (ns/item, median)", "n (bytes)", rows))
    sys.stdout.write("\n".join(out))


if __name__ == "__main__":
    main()
