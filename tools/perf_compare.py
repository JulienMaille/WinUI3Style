#!/usr/bin/env python3
"""Run the render benchmark with WinUI3Style and Fusion and enforce a ratio ceiling.

The comparison is self-normalizing: both styles are measured in the same process
type on the same machine, so runner speed cancels out. This is a budget ceiling
for order-of-magnitude regressions, not a tight baseline gate; see
docs/METHODOLOGY.md for why benchmarks never gate snapshot correctness.
"""

from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
from pathlib import Path

SAMPLE_LINE = re.compile(r"^(?P<name>[a-z0-9-]+) p50=(?P<p50>[0-9.]+) ms p95=(?P<p95>[0-9.]+) ms samples=(?P<samples>\d+)$")
PLATFORM_LINE = re.compile(r"^platform=(?P<name>.+)$")
BACKDROP_EFFECTIVE_LINE = re.compile(r"^backdrop-effective=(?P<state>solid|painted|composited)$")

# Scenes that stay gated. Item-view scenes depend heavily on model size and
# delegate work; the chrome scene is the button-family paint path that the
# style is expected to keep within reach of Fusion.
DEFAULT_GATED_SCENES = ("dense-chrome", "rich-surface-icons")


def parse_report(output: str) -> dict[str, float]:
    """Extract scene name -> p50 (ms) from render benchmark output."""
    samples: dict[str, float] = {}
    for line in output.splitlines():
        match = SAMPLE_LINE.match(line.strip())
        if match:
            samples[match["name"]] = float(match["p50"])
    return samples


def parse_platform(output: str) -> str | None:
    """Extract the Qt platform plugin name from render benchmark output."""
    platform = None
    for line in output.splitlines():
        match = PLATFORM_LINE.match(line.strip())
        if match:
            platform = match["name"]
    return platform


def parse_backdrop_effective(output: str) -> str | None:
    """Extract the published backdrop surface from render benchmark output.

    Every scene window prints one line; they must all agree, or the run
    silently mixed modes. ``composited`` is a real DWM grant, ``painted``
    is the opaque offscreen/refused fallback, ``solid`` is no backdrop.
    """
    states = set()
    for line in output.splitlines():
        match = BACKDROP_EFFECTIVE_LINE.match(line.strip())
        if match:
            states.add(match["state"])
    if len(states) > 1:
        raise ValueError(f"inconsistent backdrop-effective lines: {sorted(states)}")
    return states.pop() if states else None


def ratios(candidate: dict[str, float], baseline: dict[str, float]) -> dict[str, float]:
    """WinUI3Style/Fusion p50 ratio per scene present in both reports."""
    return {
        name: candidate[name] / baseline[name]
        for name in sorted(candidate.keys() & baseline.keys())
    }


def evaluate(scene_ratios: dict[str, float], gated: tuple[str, ...],
             max_ratio: float,
             ceilings: dict[str, float] | None = None) -> list[str]:
    """Return human-readable failures for gated scenes above the ceiling.

    ``ceilings`` maps a scene name to a per-scene ceiling that overrides
    ``max_ratio``; use it to document a standing platform-specific ratio
    instead of silently disabling the gate for that scene.
    """
    ceilings = ceilings or {}
    failures = []
    for name in gated:
        ratio = scene_ratios.get(name)
        if ratio is None:
            failures.append(f"scene '{name}' missing from one benchmark run")
        else:
            ceiling = ceilings.get(name, max_ratio)
            if ratio > ceiling:
                failures.append(
                    f"scene '{name}' p50 ratio {ratio:.2f} exceeds ceiling "
                    f"{ceiling:.2f}")
    return failures


def run_benchmark(binary: Path, style: str, rows: int, iterations: int,
                  env: dict[str, str], backdrop: str | None = None):
    """Run the benchmark once; return (p50 report, platform, backdrop state)."""
    arguments = [str(binary), f"--qstyle={style}", f"--rows={rows}",
                 f"--iterations={iterations}"]
    if backdrop:
        arguments.append(f"--backdrop={backdrop}")
    completed = subprocess.run(
        arguments,
        capture_output=True, text=True, check=True, env=env, timeout=900)
    output = completed.stdout + completed.stderr
    report = parse_report(output)
    if not report:
        raise RuntimeError(f"no 'scene p50=' lines parsed from {style} run")
    return report, parse_platform(output), parse_backdrop_effective(output)


def parse_ceiling_spec(specs: list[str]) -> dict[str, float]:
    """Parse --ceiling SCENE=RATIO arguments into a per-scene map."""
    ceilings: dict[str, float] = {}
    for spec in specs:
        name, separator, value = spec.partition("=")
        if not separator or not name or not value:
            raise ValueError(f"--ceiling expects SCENE=RATIO, got {spec!r}")
        ceilings[name] = float(value)
    return ceilings


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", type=Path, required=True,
                        help="path to winui3style_render_benchmark")
    parser.add_argument("--rows", type=int, default=10000)
    parser.add_argument("--iterations", type=int, default=40)
    parser.add_argument("--max-ratio", type=float, default=1.5,
                        help="fail when a gated scene's WinUI3Style p50 exceeds "
                             "this multiple of Fusion's p50")
    parser.add_argument("--scenes", nargs="*", default=list(DEFAULT_GATED_SCENES))
    parser.add_argument("--ceiling", action="append", default=[], metavar="SCENE=RATIO",
                        help="per-scene ceiling override of --max-ratio, e.g. "
                             "--ceiling rich-surface-icons=2.0")
    parser.add_argument("--report-only", action="store_true",
                        help="print the comparison without failing")
    parser.add_argument("--compare-backdrop", action="store_true",
                        help="compare WinUI3Style with --backdrop=mica against "
                             "--backdrop=none instead of Fusion; report only. "
                             "Uses the caller's QT_QPA_PLATFORM as-is: on a "
                             "native Windows desktop the mica run must report "
                             "backdrop-effective=composited, offscreen reports "
                             "the painted fallback (paint-path cost only)")
    options = parser.parse_args()

    env = dict(os.environ)
    if not options.compare_backdrop:
        # The Fusion comparison forces offscreen so both styles measure in
        # the same process type; the backdrop comparison must not sabotage
        # a native run the caller asked for.
        env.setdefault("QT_QPA_PLATFORM", "offscreen")

    if options.compare_backdrop:
        try:
            candidate, platform, effective = run_benchmark(
                options.binary, "winui3", options.rows, options.iterations, env,
                backdrop="mica")
        except ValueError as error:
            # Mixed backdrop-effective states across scenes: the run did not
            # measure one mode, so its numbers must not be reported.
            print(f"::error::{error}", file=sys.stderr)
            return 1
        print(f"platform={platform} backdrop-effective={effective}")
        if platform != "offscreen" and effective != "composited":
            print(f"::error::mica requested on platform '{platform}' but the "
                  f"effective backdrop is '{effective}', not 'composited'; "
                  "the numbers would not measure a DWM backdrop",
                  file=sys.stderr)
            return 1
        if platform == "offscreen":
            print("::warning::offscreen painted fallback: p50 measures the "
                  "mica paint path only, not DWM compositing", file=sys.stderr)
        baseline, _, _ = run_benchmark(
            options.binary, "winui3", options.rows, options.iterations, env,
            backdrop="none")
        print("| Scene | Mica p50 | No backdrop p50 | Ratio |")
    else:
        candidate, _, _ = run_benchmark(options.binary, "winui3", options.rows,
                                        options.iterations, env)
        baseline, _, _ = run_benchmark(options.binary, "fusion", options.rows,
                                       options.iterations, env)
        print("| Scene | WinUI3Style p50 | Fusion p50 | Ratio |")
    print("|---|---:|---:|---:|")
    scene_ratios = ratios(candidate, baseline)
    for name, ratio in scene_ratios.items():
        print(f"| {name} | {candidate[name]:.3f} ms | {baseline[name]:.3f} ms"
              f" | {ratio:.2f}x |")

    if options.report_only or options.compare_backdrop:
        return 0
    ceilings = parse_ceiling_spec(options.ceiling)
    failures = evaluate(scene_ratios, tuple(options.scenes), options.max_ratio,
                        ceilings)
    for failure in failures:
        print(f"::error::{failure}", file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
