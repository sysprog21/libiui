#!/usr/bin/env python3
"""Tests for the comparison in check-size-doc.py, on made-up text."""

import importlib.util
import sys
import unittest
from pathlib import Path

sys.dont_write_bytecode = True
SPEC = importlib.util.spec_from_file_location(
    "check_size_doc", Path(__file__).with_name("check-size-doc.py")
)
csd = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(csd)

LIMITS = csd.budget("# c\nreplay.flash 80400\nreplay.ram 32200\n")
GOOD = "`replay.flash` is 80,208 B of 80,400 B and `replay.ram` is 32,088 B of 32,200 B"


class SizeDoc(unittest.TestCase):
    def test_current_numbers_pass(self):
        self.assertEqual(csd.check(GOOD, LIMITS), [])

    def test_stale_limit_fails(self):
        self.assertTrue(csd.check(GOOD.replace("80,400", "76,608"), LIMITS))

    def test_stale_size_fails(self):
        self.assertTrue(csd.check(GOOD.replace("80,208", "76,608"), LIMITS))

    def test_size_over_the_limit_fails(self):
        self.assertTrue(csd.check(GOOD.replace("80,208", "80,500"), LIMITS))

    def test_quote_in_a_comment_does_not_count(self):
        self.assertTrue(csd.check(f"<!-- {GOOD} -->", LIMITS))

    def test_malformed_grouping_fails(self):
        self.assertTrue(csd.check(GOOD.replace("80,208", "8,0,20,8"), LIMITS))

    def test_missing_quote_fails(self):
        self.assertIn("replay.ram is not quoted", csd.check(GOOD[:50], LIMITS))


if __name__ == "__main__":
    unittest.main()
