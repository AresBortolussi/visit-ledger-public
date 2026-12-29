import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
APE=str(ROOT/('build/ape.exe' if os.name=='nt' else 'build/ape'))
# Windows cannot run the shell adapter: its tests use the packaged one.
IMPORTER=os.environ.get('APE_TEST_IMPORTER') or str(ROOT/'scripts/import-source.sh')

class NativeReader(unittest.TestCase):
    def call(self, path, reader='c'):
        env=dict(os.environ,APE_IMPORTER=IMPORTER)
        return subprocess.run([APE,'stats','--input',str(path),'--reader',reader,'--format','json'],env=env,text=True,capture_output=True)

    def test_tsv_reordered_aliases_and_escaped_quote(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/'visits.tsv'
            p.write_text('nome\tvoto\tlocale\tdata\tora\tprezzo\nAda\t4.5\t"Cafe ""Uno"""\t2026-01-02\t12:30\t12.50\n',encoding='utf-8')
            native,python=self.call(p),self.call(p,'python')
            self.assertEqual(native.returncode,0,native.stderr)
            self.assertEqual(python.returncode,0,python.stderr)
            self.assertEqual(json.loads(native.stdout),json.loads(python.stdout))

    def test_no_python_needed(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/'visits.csv'
            p.write_text('nome,voto,locale,data,ora,prezzo\nAda,4.5,Cafe,2026-01-02,12:30,12.50\n')
            env=dict(os.environ,APE_IMPORTER='/nonexistent',PATH='/nonexistent')
            r=subprocess.run([APE,'validate','--input',str(p),'--reader','c'],env=env,capture_output=True,text=True)
            self.assertEqual(r.returncode,0,r.stderr)

    def test_unsupported_never_falls_back(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/'data.yaml';p.write_text('[]')
            r=self.call(p)
            self.assertNotEqual(r.returncode,0)
            self.assertIn('C reader currently supports',r.stderr)

    def test_duplicate_headers_rejected(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/'bad.csv';p.write_text('name,vote,restaurant,date,time,name\nAda,4,Cafe,2026-01-02,12:30,9\n')
            self.assertNotEqual(self.call(p).returncode,0)

    def test_bad_date_and_quotes_rejected(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/'bad.tsv';p.write_text('name\tvote\trestaurant\tdate\ttime\tcost\nAda\t4\tCafe\t2026-02-31\t12:30\t9\n')
            self.assertNotEqual(self.call(p).returncode,0)

if __name__=='__main__':unittest.main()

class NativeJsonEquivalence(unittest.TestCase):
    def test_json_jsonl_localized_numbers_and_aliases(self):
        with tempfile.TemporaryDirectory() as directory:
            row=dict(locale='Caffè "Uno"',data='25/10/2026',ora='9:05',nome=' Ada ',prezzo='EUR 1.234,50',voto='4,5')
            for suffix,text in [('json',json.dumps({'visits':[row]},ensure_ascii=False)),('jsonl',json.dumps({**row,'prezzo':1234.50,'voto':4.5},ensure_ascii=False)+'\n')]:
                path=Path(directory)/('visits.'+suffix);path.write_text(text)
                env={**os.environ,'APE_IMPORTER':IMPORTER}
                results=[]
                for reader in ('c','python'):
                    result=subprocess.run([APE,'stats','--input',str(path),'--reader',reader,'--format','json'],env=env,capture_output=True,text=True)
                    self.assertEqual(result.returncode,0,result.stderr);results.append(json.loads(result.stdout))
                self.assertEqual(*results)
                env.update(PATH='/missing',APE_IMPORTER='/missing')
                result=subprocess.run([APE,'validate','--input',str(path),'--reader','c'],env=env,capture_output=True)
                self.assertEqual(result.returncode,0,result.stderr)

    def test_json_malformed_duplicate_depth_and_boolean(self):
        with tempfile.TemporaryDirectory() as directory:
            row=dict(restaurant='Café',date='2026-10-25',time='12:30',name='Ada',cost='12.50',vote='4.5')
            good=json.dumps(row)
            cases=[good[:-1]+',"cost":"4"}',good.replace('"12.50"','true'),good.replace('"Ada"','"A\\u0000B"'), '['*65+'0'+']'*65,good+' trailing']
            for text in cases:
                path=Path(directory)/'bad.jsonl';path.write_text(text)
                result=subprocess.run([APE,'validate','--input',str(path),'--reader','c'],capture_output=True,text=True)
                self.assertEqual(result.returncode,2,text)

class NativeDelimitedLocalization(unittest.TestCase):
    def test_semicolon_and_canonical_header_still_normalize(self):
        with tempfile.TemporaryDirectory() as directory:
            path=Path(directory)/'visits.csv'
            path.write_text('restaurant;date;time;name;cost;vote\nCaffè;25/10/2026;9:05; Ada ;"€ 1.234,50";4,5\n')
            result=subprocess.run([APE,'stats','--input',str(path),'--reader','c','--format','json'],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stderr)
            self.assertEqual(json.loads(result.stdout)[0]['total_cost'],1234.5)
