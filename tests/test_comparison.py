import json
from pathlib import Path
import subprocess
import tempfile
import unittest

BINARY = Path(__file__).resolve().parents[1] / "build" / "ape"
ROWS = """restaurant,date,time,name,cost,vote
Shared,2026-01-01,12:00,A,10.00,2
Shared,2026-01-31,12:00,A,20.00,4
Shared,2026-02-01,12:00,A,30.00,4
Shared,2026-02-28,12:00,A,20.00,5
Before,2026-01-10,12:00,A,50.00,1
After,2026-02-18,12:00,A,1.00,5
Sparse,2026-01-15,12:00,A,100.00,1
Sparse,2026-02-15,12:00,A,100.00,1
"""


class PeriodComparison(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.source = Path(self.temp.name) / "visits.csv"
        self.source.write_text(ROWS, encoding="utf-8")
        self.base = [BINARY, "compare", "--input", self.source, "--format", "json"]
        self.periods = ["--baseline-from", "2026-01-01", "--baseline-to", "2026-01-31",
                        "--from", "2026-02-01", "--to", "2026-02-28"]

    def test_comparison_exposes_population_change(self):
        result = json.loads(subprocess.check_output([*self.base, *self.periods, "--min-count", "2"]))
        self.assertEqual(result["matched_venues"], 1)
        self.assertEqual(result["baseline_only_venues"], 1)
        self.assertEqual(result["current_only_venues"], 1)
        self.assertEqual(result["insufficient_venues"], 1)
        self.assertEqual(result["baseline"]["matched"]["mean_cost_cents"], 1500)
        self.assertEqual(result["current"]["matched"]["mean_vote"], 4.5)
        self.assertEqual(result["current"]["all"]["visits"], 4)
        self.assertEqual(self.source.read_text(encoding="utf-8"), ROWS)

    def test_empty_and_overlapping_periods(self):
        result = json.loads(subprocess.check_output([*self.base, *self.periods, "--restaurant", "Unknown"]))
        self.assertIsNone(result["baseline"]["all"]["mean_cost_cents"])
        self.assertEqual(result["matched_venues"], 0)
        overlap = [*self.periods[:3], "2026-02-01", *self.periods[4:]]
        self.assertEqual(subprocess.run([*self.base, *overlap], capture_output=True).returncode, 2)
