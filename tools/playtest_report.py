"""Prints a playtest report. Exit code 0 only if the run finished and every step passed."""
import json
import sys

try:
    with open(sys.argv[1], encoding="utf-8-sig") as handle:
        report = json.load(handle)
except OSError:
    sys.exit("no report was written: the game died before the first step, or never started")
for step in report["steps"]:
    print(f"{step['step']:>2}  {step['status']:<8} {step['game_seconds']:7.1f} s  {step['name']}")
    for failure in step["failures"]:
        print("       FAILED: " + failure)
for failure in report.get("run_failures", []):
    print("run: " + failure)
good = report.get("complete") and report.get("passed")
print("PASSED" if good else "FAILED")
sys.exit(0 if good else 1)
