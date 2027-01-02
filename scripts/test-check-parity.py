#!/usr/bin/env python3
"""Tests for the comparison rules of check-parity.py.

They run without building anything: the recorded frames are made up.
"""

import importlib.util
import sys
import unittest
from pathlib import Path

sys.dont_write_bytecode = True
SPEC = importlib.util.spec_from_file_location(
    "check_parity", Path(__file__).with_name("check-parity.py")
)
cp = importlib.util.module_from_spec(SPEC)
sys.modules["check_parity"] = cp
SPEC.loader.exec_module(cp)


def frames(count=2, fill=0x40):
    return bytearray([fill]) * (cp.FRAME_BYTES * count)


def poke(data, frame, x, y, channel, value):
    data[frame * cp.FRAME_BYTES + y * cp.ROW_BYTES + x * 4 + channel] = value


class ExactFrames(unittest.TestCase):
    def test_identical(self):
        self.assertIsNone(cp.compare_frames(frames(), frames(), True, 0))

    def test_one_channel_off_fails_and_is_located(self):
        got = frames()
        poke(got, 1, 7, 9, 2, 0x41)
        msg = cp.compare_frames(frames(), got, True, 99)
        self.assertIn("frame 1", msg)
        self.assertIn("(7, 9)", msg)

    def test_frame_count_differs(self):
        self.assertIn(
            "2 frames against 1", cp.compare_frames(frames(2), frames(1), True, 0)
        )


class FrameFiles(unittest.TestCase):
    def test_partial_frame_fails_even_if_equal(self):
        cut = frames(2)[:-4]
        self.assertIn("not whole frames", cp.compare_frames(cut, cut, True, 0))

    def test_empty_fails(self):
        self.assertIn("not whole frames", cp.compare_frames(b"", b"", False, 12))


class TolerantFrames(unittest.TestCase):
    def test_small_difference_passes(self):
        got = frames()
        poke(got, 0, 3, 3, 0, 0x40 + 12)
        self.assertIsNone(cp.compare_frames(frames(), got, False, 12))

    def test_difference_over_tolerance_within_budget_passes(self):
        got = frames()
        poke(got, 0, 3, 3, 0, 0x40 + 13)  # one pixel of 115200: below 0.1%
        self.assertIsNone(cp.compare_frames(frames(), got, False, 12))

    def test_many_pixels_over_tolerance_fail(self):
        got = frames()
        for x in range(200):  # more than 0.1% of the pixels
            poke(got, 1, x % cp.SCENE_W, x // cp.SCENE_W, 1, 0x40 + 30)
        msg = cp.compare_frames(frames(), got, False, 12)
        self.assertIn("frame 1", msg)

    def test_frame_count_still_exact(self):
        self.assertIsNotNone(cp.compare_frames(frames(2), frames(1), False, 12))


class Logs(unittest.TestCase):
    def test_identical(self):
        self.assertIsNone(
            cp.compare_logs("F000 a=1\nF001 a=2\n", "F000 a=1\nF001 a=2\n")
        )

    def test_difference_names_the_line(self):
        msg = cp.compare_logs("F000 a=1\nF001 a=2\n", "F000 a=1\nF001 a=3\n")
        self.assertIn("line 1", msg)

    def test_length_differs(self):
        self.assertIn("2 log lines against 1", cp.compare_logs("a\nb\n", "a\n"))


class LogEndings(unittest.TestCase):
    def test_missing_final_newline_differs(self):
        self.assertIn("line endings", cp.compare_logs("a\nb\n", "a\nb"))


class Tolerance(unittest.TestCase):
    def test_follows_the_visual_suite(self):
        self.assertGreater(cp.rgb565_tolerance(), 0)


if __name__ == "__main__":
    unittest.main()
