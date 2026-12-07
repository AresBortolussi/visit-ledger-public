import json
from pathlib import Path
import tempfile
import unittest

from test_cli import run

ROWS = """restaurant,date,time,name,cost,vote
Delta,2026-01-01,12:00,Ada,10.00,2
Delta,2026-01-02,12:00,Ada,20.00,2
Delta,2026-02-01,12:00,Ada,30.00,4
Delta,2026-02-02,12:00,Bea,40.00,5
Stable,2026-01-01,12:00,Ada,12.00,3
Stable,2026-02-01,12:00,Ada,12.00,3
Single,2026-01-01,12:00,Ada,15.00,5
"""


class VenueAnalysis(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.source = Path(directory.name) / "visits.csv"
        self.source.write_text(ROWS, encoding="utf-8")

    def rank(self, criterion):
        return json.loads(run("rank", "--input", self.source, "--author", "Ada",
                              "--format", "json", "--sort", criterion).stdout)

    def test_statistics_and_order_use_the_same_filtered_sample(self):
        stable, delta, single = self.rank("monthly-stability")
        self.assertEqual(stable["restaurant"], "Stable")
        self.assertEqual(delta["restaurant"], "Delta")
        self.assertEqual(delta["visits"], 3)
        self.assertEqual(delta["mode_vote"], 2)
        self.assertEqual(delta["median_vote"], 2)
        self.assertAlmostEqual(delta["vote_variance"], 8 / 9)
        self.assertEqual(delta["monthly_vote_variance"], 1)
        self.assertIsNone(single["monthly_vote_variance"])
        self.assertIsNone(single["mode_vote"])
        self.assertEqual([v["restaurant"] for v in self.rank("median")], ["Single", "Stable", "Delta"])
        self.assertEqual([v["restaurant"] for v in self.rank("consistency")], ["Stable", "Delta", "Single"])

    def test_author_filter_in_visit_list(self):
        rows = json.loads(run("list", "--input", self.source, "--author", "Bea", "--format", "json").stdout)
        self.assertEqual(len(rows), 1)
        self.assertEqual(rows[0]["name"], "Bea")

    def test_longest_ago_uses_the_most_recent_matching_visit(self):
        old, delta, stable = self.rank("longest-ago")
        self.assertEqual((old["restaurant"], old["last_visit"]), ("Single", "2026-01-01"))
        self.assertEqual((delta["restaurant"], delta["last_visit"]), ("Delta", "2026-02-01"))
        self.assertEqual(stable["last_visit"], "2026-02-01")
        self.assertEqual(delta["rating_bins"], [0, 0, 2, 0, 1])

    def test_choice_profiles_filter_by_exact_mean_cost(self):
        args = ["--input", self.source, "--author", "Ada", "--format", "json"]
        results = json.loads(run("choose", *args, "--profile", "rediscover", "--max-cost", "15.00").stdout)
        self.assertEqual([row["restaurant"] for row in results], ["Single", "Stable"])
        quality = json.loads(run("choose", *args, "--profile", "quality", "--max-cost", "19.99").stdout)
        self.assertEqual([row["restaurant"] for row in quality], ["Single", "Stable"])
        budget = json.loads(run("choose", *args, "--profile", "budget", "--max-cost", "20.00").stdout)
        self.assertEqual([row["restaurant"] for row in budget], ["Stable", "Single", "Delta"])
        self.assertEqual(run("choose", *args, "--max-cost", "5.999").returncode, 2)
