import csv
import sys
import json
from pathlib import Path
import os
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
BIN = ROOT / ('build/ape.exe' if os.name=='nt' else 'build/ape')

def run(*args):
    return subprocess.run([str(BIN), *map(str, args)], text=True, capture_output=True)

class Analytics(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.path = Path(self.temp.name) / 'visits.csv'
        self.path.write_text((ROOT / 'examples/visits.csv').read_text())
    def tearDown(self):
        self.temp.cleanup()
    def test_statistics_and_money(self):
        result = run('stats', '--input', self.path, '--restaurant', 'Osteria Verde', '--format', 'json')
        self.assertEqual(result.returncode, 0, result.stderr)
        row = json.loads(result.stdout)[0]
        self.assertEqual(row['visits'], 2)
        self.assertEqual(row['total_cost'], 55.5)
        self.assertEqual(row['median_vote'], 4)
        self.assertEqual(row['stddev_vote'], .5)
    def test_rank_filter_and_quoted_name(self):
        result = run('rank', '--input', self.path, '--format', 'json', '--sort', 'cost')
        self.assertEqual(json.loads(result.stdout)[0]['restaurant'], 'Caffè, Centrale')
        result = run('rank', '--input', self.path, '--format', 'json', '--min-count', 2)
        self.assertEqual(len(json.loads(result.stdout)), 1)
    def test_date_range_empty_and_invalid(self):
        result = run('list', '--input', self.path, '--from', '2027-01-01', '--format', 'json')
        self.assertEqual(json.loads(result.stdout), [])
        self.assertEqual(run('list', '--input', self.path, '--from', '2026-02-29').returncode, 2)
    def test_atomic_add_and_escaped_json(self):
        name = 'Locale "nuovo", Roma'
        result = run('add', '--input', self.path, '--restaurant', name, '--date', '2024-02-29', '--time', '23:59', '--name', 'Ada', '--cost', '12.30', '--vote', '4.8')
        self.assertEqual(result.returncode, 0, result.stderr)
        data = json.loads(run('list', '--input', self.path, '--restaurant', name, '--format', 'json').stdout)
        self.assertEqual(data[0]['cost'], 12.3)
        before = self.path.read_bytes()
        result = run('add', '--input', self.path, '--restaurant', name, '--date', '2026-02-29', '--time', '23:59', '--name', 'Ada', '--cost', '12.30', '--vote', '6')
        self.assertEqual(result.returncode, 2)
        self.assertEqual(self.path.read_bytes(), before)
    def test_malformed_csv_and_nonfinite(self):
        for line in ('x,2026-01-01,12:00,Ada,1,nan', '"unterminated', 'x,2026-01-01,12:00,Ada,1.001,5', 'x,2026-01-01,12:00,Ada,1,6', 'x,2026-01-01,25:00,Ada,1,5'):
            self.path.write_text('restaurant,date,time,name,cost,vote\n' + line + '\n')
            self.assertEqual(run('validate', '--input', self.path).returncode, 2, line)
    def test_output_cannot_overwrite_source(self):
        before = self.path.read_bytes()
        self.assertEqual(run('stats', '--input', self.path, '--output', self.path).returncode, 2)
        self.assertEqual(self.path.read_bytes(), before)
    def test_import_legacy_and_json(self):
        legacy = Path(self.temp.name) / 'old.csv'
        legacy.write_text('location,date,time,name,price,vote\nRoma,7-11-2021,13:00,Ada,9,5\n')
        out = Path(self.temp.name) / 'normalized.csv'
        command = [sys.executable, str(ROOT / 'tools/import_data.py'), str(legacy), '--output', str(out)]
        self.assertEqual(subprocess.run(command, capture_output=True).returncode, 0)
        self.assertIn('2021-11-07', out.read_text())
        self.assertEqual(run('validate', '--input', out).returncode, 0)
        self.assertEqual(subprocess.run(command, capture_output=True).returncode, 2)
    def test_failed_import_is_not_published(self):
        source = Path(self.temp.name) / 'bad.json'
        source.write_text('[{"restaurant":"x","date":"2026-01-01","time":"12:00","name":"Ada","cost":2,"vote":6}]')
        target = Path(self.temp.name) / 'out.csv'
        result = subprocess.run([sys.executable, str(ROOT / 'tools/import_data.py'), str(source), '--output', str(target)], capture_output=True)
        self.assertEqual(result.returncode, 2)
        self.assertFalse(target.exists())
    def test_formula_neutralized_in_reports(self):
        self.path.write_text('restaurant,date,time,name,cost,vote\n=1+1,2026-01-01,12:00,@x,1,5\n')
        result = run('list', '--input', self.path, '--format', 'csv')
        row = list(csv.DictReader(result.stdout.splitlines()))[0]
        self.assertEqual(row['restaurant'], "'=1+1")
    def test_new_file_and_empty_dataset(self):
        self.path.unlink()
        self.assertEqual(run('add', '--input', self.path, '--restaurant', 'x', '--date', '2026-01-01', '--time', '12:00', '--name', 'Ada', '--cost', '0', '--vote', '0').returncode, 0)
        self.path.write_text('restaurant,date,time,name,cost,vote\n')
        self.assertEqual(json.loads(run('stats', '--input', self.path, '--format', 'json').stdout), [])
    def test_lock_prevents_lost_updates(self):
        lock_path = str(self.path)+'.lock'
        if os.name == 'nt':
            import ctypes
            create = ctypes.windll.kernel32.CreateFileW
            create.restype = ctypes.c_void_p
            handle = create(lock_path, 0xC0000000, 0, None, 4, 0x80, None)
            self.assertNotEqual(handle, ctypes.c_void_p(-1).value)
            release = lambda: ctypes.windll.kernel32.CloseHandle(ctypes.c_void_p(handle))
        else:
            import fcntl
            lock = open(lock_path, 'w')
            fcntl.lockf(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            release = lock.close
        try:
            before = self.path.read_bytes()
            result = run('add', '--input', self.path, '--restaurant', 'x', '--date', '2026-01-01', '--time', '12:00', '--name', 'Ada', '--cost', '1', '--vote', '5')
            self.assertEqual(result.returncode, 2)
            self.assertEqual(self.path.read_bytes(), before)
        finally:
            release()
    def test_non_ascii_path_and_wildcard_are_literal(self):
        folder = Path(self.temp.name) / 'Caffè è 日本'
        folder.mkdir()
        path = folder / 'visite più.csv'
        path.write_bytes(self.path.read_bytes())
        result = run('list', '--input', path, '--restaurant', 'Caffè, Centrale', '--format', 'json')
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertGreater(len(json.loads(result.stdout)), 0)
        self.assertEqual(json.loads(run('list', '--input', path, '--restaurant', '*', '--format', 'json').stdout), [])
        report = folder / 'rapporto.json'
        for _ in range(2):  # the second run replaces the first report
            self.assertEqual(run('stats', '--input', path, '--format', 'json', '--output', report).returncode, 0)
        self.assertNotIn(b'\r', report.read_bytes())
        self.assertEqual(sorted(p.name for p in folder.iterdir()), ['rapporto.json', 'visite più.csv'])
    def test_utf8_and_control_characters_rejected(self):
        for name in (b'\xff', b'\xe0\x80\x80', b'\xf4\x90\x80\x80', b'bad\x1bname'):
            self.path.write_bytes(b'restaurant,date,time,name,cost,vote\n'+name+b',2026-01-01,12:00,Ada,1,5\n')
            self.assertEqual(run('validate', '--input', self.path).returncode, 2)
    def test_many_unique_restaurants_and_determinism(self):
        with self.path.open('w') as stream:
            stream.write('restaurant,date,time,name,cost,vote\n')
            for i in range(3000):
                stream.write(f'Locale-{i:04d},2026-01-01,12:00,Ada,10.01,4\n')
        first = run('rank', '--input', self.path, '--format', 'json')
        self.assertEqual(first.returncode, 0, first.stderr)
        self.assertEqual(len(json.loads(first.stdout)), 3000)
        self.assertEqual(first.stdout, run('rank', '--input', self.path, '--format', 'json').stdout)
    def test_tsv_jsonl_and_xlsx_adapters(self):
        row = {'restaurant': 'Caffè, Centrale', 'date': '2026-10-01', 'time': '09:30', 'name': 'Ada', 'cost': '5.20', 'vote': '4.5'}
        sources = []
        tsv = Path(self.temp.name)/'data.tsv'
        with tsv.open('w', newline='') as stream:
            writer = csv.DictWriter(stream, fieldnames=row.keys(), delimiter='\t')
            writer.writeheader(); writer.writerow(row)
        sources.append(tsv)
        jsonl = Path(self.temp.name)/'data.jsonl'; jsonl.write_text(json.dumps(row)+'\n')
        sources.append(jsonl)
        try:
            import openpyxl
        except ImportError:
            openpyxl = None
        if openpyxl:
            book = openpyxl.Workbook(); sheet = book.active
            sheet.append(list(row)); sheet.append(list(row.values()))
            xlsx = Path(self.temp.name)/'data.xlsx'; book.save(xlsx); book.close(); sources.append(xlsx)
        for index, source in enumerate(sources):
            out = Path(self.temp.name)/f'converted-{index}.csv'
            result = subprocess.run([sys.executable, str(ROOT/'tools/import_data.py'), str(source), '--output', str(out)], text=True, capture_output=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            data = json.loads(run('list', '--input', out, '--format', 'json').stdout)
            self.assertEqual(data[0]['restaurant'], row['restaurant'])
            self.assertEqual(data[0]['cost'], 5.2)

if __name__ == '__main__':
    unittest.main()
