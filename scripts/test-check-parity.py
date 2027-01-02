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


class Ports(unittest.TestCase):
    def test_each_port_follows_the_one_it_is_compared_with(self):
        seen = []
        for name, against, _ in cp.PORTS:
            self.assertTrue(against is None or against in seen, name)
            seen.append(name)


class WasmPrograms(unittest.TestCase):
    class Args:
        wasm_dir = None

    def reasons(self, tools):
        which = cp.shutil.which
        cp.shutil.which = lambda tool: "/bin/" + tool if tool in tools else None
        try:
            return cp.wasm_programs(self.Args)
        finally:
            cp.shutil.which = which

    def test_no_emcc_is_a_reason_not_a_path(self):
        got = self.reasons({"node"})
        self.assertEqual(sorted(got), ["wasm", "wasm-rgb565"])
        self.assertTrue(all("emcc not found" in r for r in got.values()))

    def test_no_node_is_a_reason(self):
        got = self.reasons({"emcc"})
        self.assertTrue(all("node not found" in r for r in got.values()))

    def test_both_missing_names_both(self):
        self.assertIn("emcc and node", self.reasons(set())["wasm"])

    def test_tools_without_a_directory_is_a_reason(self):
        got = self.reasons({"emcc", "node"})
        self.assertTrue(all("--wasm-dir" in r for r in got.values()))


class M4Program(unittest.TestCase):
    class Args:
        qemu = "qemu-system-arm"
        m4_cc = "arm-none-eabi-gcc"
        size_tool = "arm-none-eabi-size"
        m4_dir = None

    def reason(self, tools):
        which = cp.shutil.which
        cp.shutil.which = lambda tool: "/bin/" + tool if tool in tools else None
        try:
            return cp.m4_program(self.Args)
        finally:
            cp.shutil.which = which

    def test_no_qemu_is_a_reason_not_a_path(self):
        self.assertEqual(
            self.reason({"arm-none-eabi-gcc", "arm-none-eabi-size"}),
            "qemu-system-arm not found",
        )

    def test_no_compiler_is_a_reason(self):
        self.assertIn(
            "arm-none-eabi-gcc not found",
            self.reason({"qemu-system-arm", "arm-none-eabi-size"}),
        )

    def test_both_missing_names_both(self):
        self.assertIn("qemu-system-arm and arm-none-eabi-gcc", self.reason(set()))

    def test_tools_without_a_directory_is_a_reason(self):
        got = self.reason(
            {"qemu-system-arm", "arm-none-eabi-gcc", "arm-none-eabi-size"}
        )
        self.assertIn("--m4-dir", got)

    def test_no_size_tool_is_a_reason(self):
        got = self.reason({"qemu-system-arm", "arm-none-eabi-gcc"})
        self.assertEqual(got, "arm-none-eabi-size not found")


class Instructions(unittest.TestCase):
    def test_median_p95_and_max(self):
        text = "\n".join(str(n) for n in range(100, 0, -1)) + "\n"
        self.assertEqual(cp.instruction_stats(text), (50, 95, 100))

    def test_median_of_an_even_count_is_the_middle(self):
        self.assertEqual(cp.instruction_stats("8000000\n10000000\n")[0], 9000000)

    def test_one_frame(self):
        self.assertEqual(cp.instruction_stats("7\n"), (7, 7, 7))

    def test_no_frames_is_none(self):
        self.assertIsNone(cp.instruction_stats(""))


class Tolerance(unittest.TestCase):
    def test_follows_the_visual_suite(self):
        self.assertGreater(cp.rgb565_tolerance(), 0)


if __name__ == "__main__":
    unittest.main()
