# SPDX-License-Identifier: GPL-2.0-or-later
import copy
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import coverage_v2 as coverage


def row(key="core:ENTITY:EXAMPLE", name="EXAMPLE"):
    return {"id": key, "kind": "core-entity", "name": name, "source": "test",
            "aliases": [], "operations": {op: copy.deepcopy(coverage.DEFAULT)
                                          for op in coverage.OPS}}


class CoverageTests(unittest.TestCase):
    def setUp(self):
        self.old = [row()]
        self.old[0]["operations"]["dwg_decode"] = {
            "state": "verified", "depth": 3, "versions": ["AC1024"],
            "witnesses": ["tests/example.cpp"], "owner": "src/example.cpp", "reason": "test evidence"}

    def test_stable_reorder_and_gain(self):
        after = copy.deepcopy(self.old) + [row("core:ENTITY:OTHER", "OTHER")]
        after[0]["operations"]["dwg_decode"]["versions"].append("AC1027")
        self.assertEqual(coverage.compare(self.old, after[::-1]), [])

    def test_loss(self):
        for change in ("identity", "operation", "depth", "witness", "version", "state"):
            with self.subTest(change=change):
                after = copy.deepcopy(self.old)
                cell = after[0]["operations"]["dwg_decode"]
                if change == "identity":
                    after = []
                elif change == "operation":
                    del after[0]["operations"]["dwg_decode"]
                elif change == "depth":
                    cell["depth"] = 2
                elif change == "witness":
                    cell["witnesses"] = ["tests/other.cpp"]
                elif change == "version":
                    cell["versions"] = ["AC1027"]
                else:
                    cell["state"] = "partial"
                try:
                    errors = coverage.compare(self.old, after)
                except ValueError:
                    errors = ["invalid"]
                self.assertTrue(errors)

    def test_alias_and_na(self):
        after = copy.deepcopy(self.old)
        after[0]["aliases"] = ["OTHER"]
        self.assertFalse(coverage.compare(self.old, after))
        after.append(row("core:ENTITY:OTHER", "OTHER"))
        with self.assertRaises(ValueError):
            coverage.validate(after)
        after = copy.deepcopy(self.old)
        after[0]["operations"]["dxf_read"].update(state="n/a", versions=["AC1024"])
        with self.assertRaises(ValueError):
            coverage.validate(after)
        after[0]["operations"]["dxf_read"]["rule"] = "reviewed spec rule"
        self.assertTrue(coverage.compare(self.old, after))

    def test_partial_cannot_disappear(self):
        old = copy.deepcopy(self.old)
        old[0]["operations"]["dwg_decode"].update(state="partial", depth=0)
        self.assertTrue(coverage.compare(old, [row()]))


if __name__ == "__main__":
    unittest.main()
