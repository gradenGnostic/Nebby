#!/usr/bin/env python3
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

RUNNER = Path(__file__).with_name("run-graphics-game.py")


class SupervisorTests(unittest.TestCase):
    def test_backend_failure_retries_ordinary_launch_once(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            child = root / "child.py"
            child.write_text("import os,sys\nprint('ordinary' if os.getenv('DISABLE_LSFG') == '1' else 'lsfg-vk: An error occurred during initialization',flush=True)\nsys.exit(0 if os.getenv('DISABLE_LSFG') == '1' else 1)\n")
            plan = root / "plan.json"
            plan.write_text(json.dumps(dict(executable=sys.executable, arguments=[str(child)], working_directory=directory,
                environment={"LSFG_LEGACY":"1"}, unset_environment=["DISABLE_LSFG"])))
            result = subprocess.run([sys.executable, str(RUNNER), "--plan", str(plan)], capture_output=True, timeout=10)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(result.stdout.count(b"retrying once"), 1)
            self.assertIn(b"ordinary", result.stdout)

    def test_unrelated_failure_is_not_retried(self):
        with tempfile.TemporaryDirectory() as directory:
            plan = Path(directory) / "plan.json"
            plan.write_text(json.dumps(dict(executable=sys.executable, arguments=["-c", "print('unrelated');raise SystemExit(7)"],
                working_directory=directory, environment={}, unset_environment=[])))
            result = subprocess.run([sys.executable, str(RUNNER), "--plan", str(plan)], capture_output=True, timeout=10)
            self.assertEqual(result.returncode, 7)
            self.assertNotIn(b"retrying", result.stdout)

    def test_no_restart_after_successful_swapchain_initialization(self):
        with tempfile.TemporaryDirectory() as directory:
            plan = Path(directory) / "plan.json"
            plan.write_text(json.dumps(dict(executable=sys.executable,
                arguments=["-c", "print('lsfg-vk: An error recovered');print('lsfg-vk: Swapchain context created (using 5 images).');raise SystemExit(7)"],
                working_directory=directory, environment={}, unset_environment=[])))
            result = subprocess.run([sys.executable, str(RUNNER), "--plan", str(plan)], capture_output=True, timeout=10)
            self.assertEqual(result.returncode, 7)
            self.assertNotIn(b"retrying", result.stdout)


if __name__ == "__main__":
    unittest.main()
