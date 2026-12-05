#!/usr/bin/env python3
"""Check that factor effects average every pass over the same cells."""

import math
import unittest

import factorial


class BalancedCells(unittest.TestCase):
    def test_cell_missing_from_one_pass_is_dropped_from_all(self):
        # Factor A1 (Opts bit 1) halves the time in cell "small" and has no effect in
        # cell "large". Pass 2 lacks "large", so averaging pass 2 over "small" alone
        # would report a larger effect than pass 1.
        design = (0, 1)
        cells = {}
        for run in ("pass-1", "pass-2"):
            cells[(run, "i32", "RandomConstantSize", 16)] = {0: math.log(2.0), 1: math.log(1.0)}
        cells[("pass-1", "i32", "RandomConstantSize", 1 << 20)] = {0: math.log(4.0), 1: math.log(4.0)}
        effect = factorial.contrasts(cells, design, [("A1",)])[("A1",)]
        summary = factorial.summarize(effect, lambda e, w, n: True)
        self.assertEqual(summary["passes"], 2)
        self.assertAlmostEqual(summary["change"], -50.0)
        self.assertAlmostEqual(summary["low"], -50.0)

    def test_cell_missing_an_opts_in_one_pass_is_dropped_from_all(self):
        cells = {}
        for run in ("pass-1", "pass-2"):
            cells[(run, "i64", "HeapSort", 16)] = {0: 0.0, 201: 0.0}
        cells[("pass-1", "i64", "HeapSort", 1 << 20)] = {0: 0.0, 201: 0.0}
        cells[("pass-2", "i64", "HeapSort", 1 << 20)] = {0: 0.0}
        kept = factorial.balanced(cells, {0, 201})
        self.assertEqual(set(kept), {("pass-1", "i64", "HeapSort", 16), ("pass-2", "i64", "HeapSort", 16)})


if __name__ == "__main__":
    unittest.main()
