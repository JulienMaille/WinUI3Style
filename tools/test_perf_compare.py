#!/usr/bin/env python3
"""Mechanism tests for the render benchmark report parser and ratio ceiling."""

from __future__ import annotations

import unittest

from perf_compare import (evaluate, parse_backdrop_effective, parse_ceiling_spec,
                          parse_platform, parse_report, ratios)


SAMPLE_OUTPUT = """\
style=WinUI3::Style
tokens-uncached ns/call=220.3 checksum=1069555253000000
tokens-cached ns/call=83.1 checksum=1069555253000000
button-accent-paint p50=1350.0 ns p95=1400.0 ns samples=40
list-icons p50=0.838 ms p95=0.977 ms samples=40
table-icons p50=1.802 ms p95=2.070 ms samples=40
dense-chrome p50=1.104 ms p95=1.198 ms samples=40
This plugin does not support propagateSizeHints()
"""


class ParseReportTest(unittest.TestCase):
    def test_extracts_scene_p50_lines_only(self):
        report = parse_report(SAMPLE_OUTPUT)
        self.assertEqual(report, {
            "list-icons": 0.838,
            "table-icons": 1.802,
            "dense-chrome": 1.104,
        })

    def test_empty_output_raises_keyerror_free_dict(self):
        self.assertEqual(parse_report(""), {})

    def test_ns_lines_do_not_leak_into_ms_report(self):
        self.assertNotIn("button-accent-paint", parse_report(SAMPLE_OUTPUT))


class BackdropStateTest(unittest.TestCase):
    def test_extracts_platform_and_composited_state(self):
        output = ("platform=windows\n"
                  "backdrop-effective=composited\n"
                  "backdrop-effective=composited\n")
        self.assertEqual(parse_platform(output), "windows")
        self.assertEqual(parse_backdrop_effective(output), "composited")

    def test_painted_fallback_state(self):
        self.assertEqual(
            parse_backdrop_effective("backdrop-effective=painted\n"), "painted")

    def test_missing_lines_return_none(self):
        self.assertIsNone(parse_platform(SAMPLE_OUTPUT))
        self.assertIsNone(parse_backdrop_effective(SAMPLE_OUTPUT))

    def test_inconsistent_states_raise(self):
        output = ("backdrop-effective=composited\n"
                  "backdrop-effective=solid\n")
        with self.assertRaises(ValueError):
            parse_backdrop_effective(output)


class RatiosTest(unittest.TestCase):
    def test_ratio_uses_common_scenes(self):
        candidate = {"dense-chrome": 1.4, "rich-surface-icons": 2.4, "extra": 1.0}
        baseline = {"dense-chrome": 1.0, "rich-surface-icons": 3.0}
        ratios_seen = ratios(candidate, baseline)
        self.assertEqual(sorted(ratios_seen), ["dense-chrome", "rich-surface-icons"])
        self.assertAlmostEqual(ratios_seen["dense-chrome"], 1.4)
        self.assertAlmostEqual(ratios_seen["rich-surface-icons"], 0.8)


class EvaluateTest(unittest.TestCase):
    def test_fails_missing_scene(self):
        failures = evaluate({"dense-chrome": 1.0}, ("dense-chrome", "rich-surface-icons"),
                            2.0)
        self.assertEqual(len(failures), 1)
        self.assertIn("missing", failures[0])

    def test_fails_above_ceiling(self):
        failures = evaluate({"dense-chrome": 2.5}, ("dense-chrome",), 2.0)
        self.assertEqual(len(failures), 1)
        self.assertIn("exceeds ceiling 2.00", failures[0])

    def test_passes_at_and_below_ceiling(self):
        self.assertEqual(evaluate({"dense-chrome": 2.0}, ("dense-chrome",), 2.0), [])
        self.assertEqual(evaluate({"dense-chrome": 1.2}, ("dense-chrome",), 2.0), [])

    def test_per_scene_ceiling_overrides_default(self):
        self.assertEqual(
            evaluate({"rich-surface-icons": 1.79}, ("rich-surface-icons",), 1.5,
                     {"rich-surface-icons": 2.0}),
            [])
        failures = evaluate({"rich-surface-icons": 2.1}, ("rich-surface-icons",), 1.5,
                            {"rich-surface-icons": 2.0})
        self.assertEqual(len(failures), 1)
        self.assertIn("exceeds ceiling 2.00", failures[0])

    def test_unlisted_scenes_keep_default_ceiling(self):
        failures = evaluate({"dense-chrome": 1.6, "rich-surface-icons": 1.79},
                            ("dense-chrome", "rich-surface-icons"), 1.5,
                            {"rich-surface-icons": 2.0})
        self.assertEqual(len(failures), 1)
        self.assertIn("dense-chrome", failures[0])


class ParseCeilingTest(unittest.TestCase):
    def test_parses_name_ratio_pairs(self):
        self.assertEqual(parse_ceiling_spec(["a=2.0", "b=3"]), {"a": 2.0, "b": 3.0})

    def test_rejects_malformed_spec(self):
        with self.assertRaises(ValueError):
            parse_ceiling_spec(["no-separator"])
        with self.assertRaises(ValueError):
            parse_ceiling_spec(["=2.0"])


if __name__ == "__main__":
    unittest.main()
