import csv
import json
from pathlib import Path
import os
import subprocess
import tempfile
import unittest

BIN = Path(__file__).resolve().parents[1] / ('build/ape.exe' if os.name=='nt' else 'build/ape')

class Diagnostics(unittest.TestCase):
 def setUp(self):
  self.temp=tempfile.TemporaryDirectory();self.addCleanup(self.temp.cleanup)
  self.file=Path(self.temp.name)/'visits.csv'
  self.file.write_text('restaurant,date,time,name,cost,vote\nA,2026-02-01,12:00,Ada,10,4\nA,2026-01-01,12:00,Ada,20,3\nA,2026-02-01,12:00,Ada,10,4\nB,2026-02-02,12:00,Bob,15,5\n')
 def run_report(self,command,*args):
  result=subprocess.run([str(BIN),command,'--input',str(self.file),'--format','json',*args],capture_output=True,text=True)
  self.assertEqual(result.returncode,0,result.stderr)
  return json.loads(result.stdout)
 def test_months_are_chronological_and_keep_all_observations(self):
  rows=self.run_report('timeline')
  self.assertEqual([r['month'] for r in rows],['2026-01','2026-02'])
  self.assertEqual(rows[1]['visits'],3);self.assertEqual(rows[1]['total_cost'],35)
  self.assertAlmostEqual(rows[1]['mean_vote'],13/3,places=6)
 def test_duplicate_detection_does_not_modify_or_remove_data(self):
  before=self.file.read_bytes();rows=self.run_report('duplicates')
  self.assertEqual(len(rows),1);self.assertEqual(rows[0]['occurrences'],2)
  self.assertEqual(rows[0]['restaurant'],'A');self.assertEqual(self.file.read_bytes(),before)
 def test_filters_apply_before_aggregation(self):
  self.assertEqual(self.run_report('timeline','--restaurant','B')[0]['total_cost'],15)
  self.assertEqual(self.run_report('duplicates','--from','2027-01-01'),[])
 def test_near_duplicates_are_distinct(self):
  self.file.write_text(self.file.read_text().replace('A,2026-02-01,12:00,Ada,10,4\n','A,2026-02-01,12:00,Ada,10,4.1\n',1))
  self.assertEqual(self.run_report('duplicates'),[])
