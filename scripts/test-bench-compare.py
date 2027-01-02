#!/usr/bin/env python3
"""Tests for the noise gate of bench-compare.py, on made-up CSV files."""

import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).with_name("bench-compare.py")


def csv(**metrics):
    """A bench-raster CSV with one scene; keys are metric names."""
    lines = ["scene,mode,metric,value"]
    lines += [f"form,steady,{k},{v}" for k, v in metrics.items()]
    lines.append("form,steady,checksum,0badc0de")
    return "\n".join(lines) + "\n"


def run(a, b, control=None, *extra):
    """Return (exit status, stdout, stderr) of a comparison."""
    with tempfile.TemporaryDirectory() as tmp:
        cmd = [sys.executable, "-I", str(SCRIPT)]
        for name, text in (("a", a), ("b", b), ("control", control)):
            if text is None:
                continue
            path = Path(tmp, f"{name}.csv")
            path.write_text(text, encoding="utf-8")
            cmd += [str(path)] if name != "control" else ["--control", str(path)]
        cmd += extra
        p = subprocess.run(cmd, capture_output=True, text=True, check=False)
        return p.returncode, p.stdout, p.stderr


class NoiseGate(unittest.TestCase):
    def test_identical_runs_are_not_slower(self):
        run_csv = csv(real_median_ns=1000, raster_instr=50000)
        status, out, _ = run(run_csv, run_csv, run_csv)
        self.assertEqual(status, 0)
        self.assertNotIn("SLOWER", out)

    def test_slowdown_inside_the_noise_passes(self):
        a = csv(real_median_ns=1000)
        b = csv(real_median_ns=1080)
        c = csv(real_median_ns=1050)  # control is 5% off: 10% allowed
        status, out, _ = run(a, b, c)
        self.assertEqual(status, 0)
        self.assertNotIn("SLOWER", out)

    def test_slowdown_above_the_noise_fails(self):
        a = csv(real_median_ns=1000)
        b = csv(real_median_ns=1150)
        c = csv(real_median_ns=1050)
        status, out, err = run(a, b, c)
        self.assertEqual(status, 1)
        self.assertIn("SLOWER", out)
        self.assertIn("slower than the noise", err)

    def test_instruction_count_is_gated_by_the_floor(self):
        a = csv(raster_instr=100000)
        self.assertEqual(run(a, csv(raster_instr=100500))[0], 0)
        self.assertEqual(run(a, csv(raster_instr=102000))[0], 1)
        self.assertEqual(run(a, csv(raster_instr=102000), a)[0], 1)

    def test_faster_never_fails(self):
        a = csv(real_median_ns=1000, raster_instr=1000)
        b = csv(real_median_ns=500, raster_instr=500)
        self.assertEqual(run(a, b, a)[0], 0)

    def test_without_a_control_timing_is_only_reported(self):
        a = csv(real_median_ns=1000)
        b = csv(real_median_ns=5000)
        status, out, _ = run(a, b)
        self.assertEqual(status, 0)
        self.assertNotIn("SLOWER", out)

    def test_ungated_metrics_do_not_fail(self):
        a = csv(real_median_ns=1000, cb_total=10)
        b = csv(real_median_ns=1000, cb_total=99)
        self.assertEqual(run(a, b, a)[0], 0)

    def test_checksum_difference_still_fails(self):
        a = csv(real_median_ns=1000)
        b = a.replace("0badc0de", "deadbeef")
        status, _, err = run(a, b, a)
        self.assertEqual(status, 1)
        self.assertIn("checksum", err)

    def test_change_of_exactly_the_floor_passes(self):
        a = csv(real_median_ns=1000)
        self.assertEqual(run(a, csv(real_median_ns=1010), a)[0], 0)

    def test_growth_from_zero_fails(self):
        a = csv(raster_instr=0)
        self.assertEqual(run(a, csv(raster_instr=5), a)[0], 1)

    def test_control_without_the_metric_is_an_error(self):
        a = csv(real_median_ns=1000)
        status, _, err = run(a, a, csv(cb_total=1))
        self.assertEqual(status, 1)
        self.assertIn("control has no", err)

    def test_instruction_count_missing_from_b_fails(self):
        a = csv(real_median_ns=1000, raster_instr=5)
        status, _, err = run(a, csv(real_median_ns=1000))
        self.assertEqual(status, 1)
        self.assertIn("missing from b", err)

    def test_checksum_missing_from_b_fails(self):
        a = csv(real_median_ns=1000)
        b = a.replace("form,steady,checksum,0badc0de\n", "")
        status, _, err = run(a, b)
        self.assertEqual(status, 1)
        self.assertIn("checksum(s) missing from b", err)

    def test_filters_limit_the_missing_rows(self):
        a = csv(real_median_ns=1000, raster_instr=5)
        b = csv(real_median_ns=1000).replace("form,steady,checksum,0badc0de\n", "")
        self.assertEqual(run(a, b, None, "--metric", "real_median")[0], 0)
        self.assertEqual(
            run(a, b, None, "--metric", "real_median", "--scene", "form")[0], 0
        )
        self.assertEqual(run(a, b, None, "--metric", "instr")[0], 1)

    def test_nan_floor_is_refused(self):
        a = csv(real_median_ns=1000)
        self.assertEqual(run(a, a, a, "--floor", "nan")[0], 2)

    def test_margin_and_floor_are_adjustable(self):
        a = csv(real_median_ns=1000)
        b = csv(real_median_ns=1030)
        self.assertEqual(run(a, b, a)[0], 1)
        self.assertEqual(run(a, b, a, "--floor", "0.05")[0], 0)


if __name__ == "__main__":
    unittest.main()
