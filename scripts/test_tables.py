# test_tables.py -- unit test for tables.py (CSV -> markdown tables).
# Run: python3 -I scripts/test_tables.py

import os
import subprocess
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
FIXTURE = os.path.join(HERE, "fixtures", "sample.csv")
VARIANTS = ["MutexQueue", "MutexLinkedQueue", "TwoLockQueue",
            "TwoLockQueueDeferred", "LockFreeRing1024"]


def render(*args):
    out = subprocess.run([sys.executable, "-I", os.path.join(HERE, "tables.py"), FIXTURE, *args],
                         check=True, capture_output=True, text=True).stdout
    return [l for l in out.splitlines() if l.startswith("|")]


def cells(line):
    return [c.strip() for c in line.strip("|").split("|")]


def row_for(rows, label):
    return next(cells(r) for r in rows if cells(r)[0] == label)


class ByMix(unittest.TestCase):
    def setUp(self):
        self.rows = render("--by", "mix", "--payload", "array")

    def test_header_lists_variants_in_fixed_order(self):
        self.assertEqual(cells(self.rows[0])[1:], VARIANTS)

    def test_fastest_cell_per_row_is_bold(self):
        r1x1 = row_for(self.rows, "1P x 1C")
        self.assertEqual(r1x1[5], "**801.6**")
        self.assertEqual([c for c in r1x1[1:] if c.startswith("**")], ["**801.6**"])

    def test_fail_cell_renders_as_fail(self):
        r15x1 = row_for(self.rows, "15P x 1C")
        self.assertEqual(r15x1[2], "FAIL")
        self.assertEqual(r15x1[4], "**3500.0**")


class Timeout(unittest.TestCase):
    def test_timeout_cell_renders_as_timeout(self):
        rows = render("--by", "mix", "--payload", "array")
        self.assertEqual(row_for(rows, "8P x 1C")[3], "TIMEOUT")


class ByN(unittest.TestCase):
    def test_rows_are_payload_sizes(self):
        rows = render("--by", "n", "--payload", "array")
        self.assertEqual(cells(rows[2])[0], "4096")


if __name__ == "__main__":
    unittest.main()
