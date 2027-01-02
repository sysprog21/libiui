#!/usr/bin/env python3
"""Tests for the make command size-cost.py runs, with make and the tools
replaced: the archive of the Arm toolchain is built with the Arm compiler
even when the environment names another one."""

import importlib.util
import subprocess
import sys
import unittest
from pathlib import Path
from unittest import mock

sys.dont_write_bytecode = True
SPEC = importlib.util.spec_from_file_location(
    "size_cost", Path(__file__).with_name("size-cost.py")
)
sc = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(sc)


class MakeCommand(unittest.TestCase):
    def make_args(self, profile, prefix, env):
        seen = []

        def fake(cmd, **_):
            seen.append(cmd)
            return subprocess.CompletedProcess(cmd, 0, "", "")

        m = object.__new__(sc.Measurer)
        m.env, m.profile, m.prefix, m.jobs, m.count = env, profile, prefix, 1, 0
        m.cc = [prefix + "gcc"] if prefix else ["cc"]
        m.tmp = Path(self.id() + ".tmp")
        m.sized = lambda *files: [1, 2, 3]
        with mock.patch.object(sc.subprocess, "run", side_effect=fake):
            with mock.patch.object(Path, "mkdir"), mock.patch.object(
                Path, "write_text"
            ):
                m.measure("")
        return next(c for c in seen if c[0] == "make")

    def test_arm_archive_uses_the_arm_compiler_despite_the_environment(self):
        args = self.make_args("mcu", "arm-none-eabi-", {"CC": "gcc", "AR": "ar"})
        self.assertIn("CC=arm-none-eabi-gcc", args)
        self.assertIn("AR=arm-none-eabi-ar", args)

    def test_host_archive_keeps_the_environment_compiler(self):
        args = self.make_args("test", "", {"CC": "clang"})
        self.assertFalse([a for a in args if a.startswith(("CC=", "AR="))])


if __name__ == "__main__":
    unittest.main()
