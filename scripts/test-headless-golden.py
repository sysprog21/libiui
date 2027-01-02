#!/usr/bin/env python3
"""Tests for the golden-image and visual-comparison paths of headless-test.py.

These run without a built library: the per-image work is stubbed out.
"""

import contextlib
import importlib.util
import io
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.dont_write_bytecode = True
SPEC = importlib.util.spec_from_file_location(
    "headless_test", Path(__file__).with_name("headless-test.py")
)
ht = importlib.util.module_from_spec(SPEC)
sys.modules["headless_test"] = ht
SPEC.loader.exec_module(ht)


def run_main(*argv):
    """Run main() quietly; return its exit status."""
    with contextlib.redirect_stdout(io.StringIO()):
        return ht.main(list(argv))


def img(*pixels):
    return (len(pixels), 1, list(pixels))


class GoldenExitStatus(unittest.TestCase):
    def setUp(self):
        self.lib = tempfile.NamedTemporaryFile(suffix=".a")
        self.addCleanup(self.lib.close)

    def golden(self, fail):
        def fake(name, generate=False, **_):
            if name in fail:
                return False, {"error": "forced failure"}
            return True, {"action": "generated"}

        with mock.patch.object(ht, "run_visual_test", side_effect=fake):
            return run_main("--lib", self.lib.name, "--golden")

    def test_all_pass_exits_zero(self):
        self.assertEqual(self.golden(set()), 0)

    def test_single_failure_exits_nonzero(self):
        self.assertNotEqual(self.golden({next(iter(ht.TESTS))}), 0)

    def test_all_fail_exits_nonzero(self):
        self.assertNotEqual(self.golden(set(ht.TESTS)), 0)


class Comparison(unittest.TestCase):
    A = (10, 20, 30, 255)

    def test_exact_detects_one_off_channel(self):
        b = (10, 20, 31, 255)
        self.assertFalse(ht.compare_images(img(self.A), img(b))[0])

    def test_exact_accepts_identical(self):
        self.assertTrue(ht.compare_images(img(self.A), img(self.A))[0])

    def test_tolerant_accepts_small_channel_diff_within_budget(self):
        b = (12, 20, 30, 255)
        self.assertTrue(ht.compare_images(img(self.A), img(b), 2, 100.0)[0])

    def test_tolerant_rejects_large_channel_diff(self):
        b = (13, 20, 30, 255)
        self.assertFalse(ht.compare_images(img(self.A), img(b), 2, 0.1)[0])

    def test_tolerant_pixel_budget(self):
        a = img(*([self.A] * 1000))
        px = [self.A] * 1000
        px[0] = (99, 99, 99, 255)
        self.assertTrue(ht.compare_images(a, (1000, 1, px), 2, 0.1)[0])
        px[1] = (99, 99, 99, 255)
        self.assertFalse(ht.compare_images(a, (1000, 1, px), 2, 0.1)[0])

    def test_empty_image_fails(self):
        self.assertFalse(ht.compare_images((0, 0, []), (0, 0, []))[0])

    def test_size_mismatch_fails(self):
        self.assertFalse(ht.compare_images(img(self.A), img(self.A, self.A))[0])


class PngDecode(unittest.TestCase):
    @staticmethod
    def png(rows):
        """Build an RGBA PNG from (filter_type, filtered_bytes) rows."""
        import struct
        import zlib

        w = len(rows[0][1]) // 4
        raw = b"".join(bytes([f]) + bytes(d) for f, d in rows)

        def chunk(t, d):
            return (
                struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
            )

        return (
            b"\x89PNG\r\n\x1a\n"
            + chunk(b"IHDR", struct.pack(">IIBBBBB", w, len(rows), 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw))
            + chunk(b"IEND", b"")
        )

    def read(self, rows):
        with tempfile.NamedTemporaryFile(suffix=".png") as f:
            f.write(self.png(rows))
            f.flush()
            return ht.read_png(Path(f.name))[2]

    def test_sub_filter_is_reversed(self):
        # Sub: each byte adds the byte one pixel (4 bytes) to the left.
        px = self.read([(1, [10, 20, 30, 255, 1, 1, 1, 0])])
        self.assertEqual(px, [(10, 20, 30, 255), (11, 21, 31, 255)])

    def test_up_filter_is_reversed(self):
        px = self.read([(0, [5, 6, 7, 8]), (2, [1, 1, 1, 1])])
        self.assertEqual(px, [(5, 6, 7, 8), (6, 7, 8, 9)])


class Options(unittest.TestCase):
    def test_bad_max_diff_percent_rejected(self):
        for bad in ("inf", "nan", "-1", "101"):
            with self.subTest(bad=bad):
                with self.assertRaises(SystemExit), contextlib.redirect_stderr(
                    io.StringIO()
                ):
                    run_main("--max-diff-percent", bad, "--list")


class VisualGate(unittest.TestCase):
    def test_empty_golden_dir_fails(self):
        with tempfile.TemporaryDirectory() as d, tempfile.NamedTemporaryFile() as lib:
            with mock.patch.object(ht, "GOLDEN_DIR", Path(d)):
                self.assertEqual(run_main("--lib", lib.name, "--visual"), 1)

    def test_tolerance_requires_tolerant(self):
        with self.assertRaises(SystemExit), contextlib.redirect_stderr(io.StringIO()):
            run_main("--tolerance", "4", "--list")

    def test_exact_and_tolerant_conflict(self):
        with self.assertRaises(SystemExit), contextlib.redirect_stderr(io.StringIO()):
            run_main("--exact", "--tolerant", "--list")


if __name__ == "__main__":
    unittest.main()
