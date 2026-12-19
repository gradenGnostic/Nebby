#!/usr/bin/env python3
import importlib.util
from pathlib import Path
import unittest

spec = importlib.util.spec_from_file_location("report", Path(__file__).with_name("graphics-benchmark-report.py"))
report = importlib.util.module_from_spec(spec)
spec.loader.exec_module(report)


class ReportTests(unittest.TestCase):
    def test_no_multiplied_estimate_or_implicit_gameplay(self):
        summary = report.summarize("frametime: 60 s: 1200 frames in 60.0 s, mean 20.0 fps, 1% low 10.0 fps")
        self.assertIsNone(summary["gameplay_real_fps"])
        self.assertIsNone(summary["displayed_fps"])

    def test_counted_outputs_not_multiplier(self):
        text = "[NEBBY_LSFG_TELEMETRY] elapsed_s=5 interval_s=5 real_success=50 output_success=90 real_errors=2 output_errors=3"
        summary = report.summarize(text)
        interval = summary["measured_presentation_intervals"][0]
        self.assertEqual(interval["real_present_fps"], 10)
        self.assertEqual(interval["queued_output_fps"], 18)
        self.assertIsNone(summary["displayed_fps"])


if __name__ == "__main__":
    unittest.main()
