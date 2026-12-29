import csv
import hashlib
import importlib.util
import io
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
APE=str(ROOT/('build/ape.exe' if os.name=='nt' else 'build/ape'))
# Windows cannot run the shell adapter: its tests use the packaged one.
IMPORTER=os.environ.get('APE_TEST_IMPORTER') or str(ROOT/'scripts/import-source.sh')
HEADERS=['restaurant','date','time','name','cost','vote']
ROW=['Locale, Uno','2026-10-25','12:30','Ada','12.50','4.5']


def fixtures(directory):
    paths=[]
    for name,delimiter,encoding in [('plain.csv',',','utf-8'),('italian.csv',';','cp1252'),('data.tsv','\t','utf-8'),('data.txt','|','utf-16')]:
        path=directory/name
        with path.open('w',encoding=encoding,newline='') as stream:
            writer=csv.writer(stream,delimiter=delimiter);writer.writerow(HEADERS);writer.writerow(ROW)
        paths.append(path)
    data=dict(zip(HEADERS,ROW))
    for name,value in [('data.json',json.dumps([data])),('envelope.json',json.dumps({'visits':[data]})),('data.ndjson',json.dumps(data)+'\n'),('data.xml','<visits><visit>'+''.join(f'<{k}>{v}</{k}>' for k,v in data.items())+'</visit></visits>'),('data.yaml','- '+ '\n  '.join(f'{k}: "{v}"' for k,v in data.items()))]:
        path=directory/name;path.write_text(value);paths.append(path)
    import openpyxl
    for extension in ('xlsx','xlsm'):
        book=openpyxl.Workbook();book.active.append(HEADERS);book.active.append(ROW)
        path=directory/('data.'+extension);book.save(path);book.close();paths.append(path)
    import xlwt
    book=xlwt.Workbook();sheet=book.add_sheet('visits')
    for r,row in enumerate([HEADERS,ROW]):
        for c,value in enumerate(row):sheet.write(r,c,value)
    path=directory/'data.xls';book.save(str(path));paths.append(path)
    from odf.opendocument import OpenDocumentSpreadsheet
    from odf.table import Table,TableRow,TableCell
    from odf.text import P
    book=OpenDocumentSpreadsheet();sheet=Table(name='visits')
    for values in (HEADERS,ROW):
        row=TableRow()
        for value in values:
            cell=TableCell(valuetype='string');cell.addElement(P(text=value));row.addElement(cell)
        sheet.addElement(row)
    book.spreadsheet.addElement(sheet);path=directory/'data.ods';book.save(str(path));paths.append(path)
    return paths


class SourceDistribution(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.root=Path(self.temp.name)
        self.env={**os.environ,'APE_IMPORTER':IMPORTER,'APE_PYTHON':sys.executable}
    def tearDown(self):self.temp.cleanup()
    def test_all_formats_are_normalized_before_c_statistics(self):
        for path in fixtures(self.root):
            before=hashlib.sha256(path.read_bytes()).hexdigest()
            result=subprocess.run([APE,'stats','--input',str(path),'--format','json'],env=self.env,text=True,capture_output=True)
            self.assertEqual(result.returncode,0,path.name+': '+result.stderr)
            report=json.loads(result.stdout)[0]
            self.assertEqual(report['restaurant'],'Locale, Uno');self.assertEqual(report['mean_vote'],4.5);self.assertEqual(report['total_cost'],12.5)
            self.assertEqual(hashlib.sha256(path.read_bytes()).hexdigest(),before)
    def test_wizard_only_path_and_format_and_no_shell_expansion(self):
        path=(self.root/'report $(touch INJECTED).json').resolve()
        path.write_text(json.dumps([dict(zip(HEADERS,ROW))]))
        result=subprocess.run([APE],input=str(path)+'\n\n',cwd=self.root,env=self.env,text=True,capture_output=True)
        self.assertEqual(result.returncode,0,result.stderr);self.assertIn('Locale, Uno',result.stdout);self.assertFalse((self.root/'INJECTED').exists())
        self.assertEqual(result.stderr.count('Percorso assoluto'),1)
    def test_canonical_header_with_legacy_encoding_and_blank_rows(self):
        path=self.root/'legacy.csv'
        row=ROW.copy();row[0]='Caffè Romano'
        stream=io.StringIO();writer=csv.writer(stream);writer.writerow(HEADERS);writer.writerow(row);writer.writerow([])
        path.write_bytes(stream.getvalue().encode('cp1252'))
        result=subprocess.run([APE,'stats','--input',str(path),'--format','json'],env=self.env,text=True,capture_output=True)
        self.assertEqual(result.returncode,0,result.stderr)
        self.assertEqual(json.loads(result.stdout)[0]['restaurant'],'Caffè Romano')
    def test_c_only_path_needs_no_adapter(self):
        result=subprocess.run([APE,'validate','--input',str(ROOT/'examples/visits.csv')],env={**os.environ,'APE_IMPORTER':'/missing/python'},text=True,capture_output=True)
        self.assertEqual(result.returncode,0,result.stderr)
    def test_import_failure_cleans_temporary_data(self):
        path=self.root/'bad.json';path.write_text('[{"wrong":1}]')
        result=subprocess.run([APE,'stats','--input',str(path)],env={**self.env,'TMPDIR':str(self.root)},text=True,capture_output=True)
        self.assertEqual(result.returncode,2);self.assertEqual(list(self.root.glob('ape-*')),[])
    def test_output_cannot_replace_original_multiformat_file(self):
        path=self.root/'data.json';path.write_text(json.dumps([dict(zip(HEADERS,ROW))]));before=path.read_bytes()
        result=subprocess.run([APE,'stats','--input',str(path),'--output',str(path)],env=self.env,capture_output=True)
        self.assertEqual(result.returncode,2);self.assertEqual(path.read_bytes(),before)
    def test_unsupported_and_invalid_inputs_are_reported(self):
        for name,text in [('bad.yaml','[unterminated'),('bad.json','{"data":[],"data":[]}'),('bad.xml','<!DOCTYPE x><x/>')]:
            source=self.root/name;source.write_text(text)
            result=subprocess.run([sys.executable,str(ROOT/'tools/import_data.py'),str(source),'--output',str(self.root/'output.csv')],text=True,capture_output=True)
            self.assertEqual(result.returncode,2);self.assertNotIn('Traceback',result.stderr)
            self.assertFalse((self.root/'output.csv').exists())
    @unittest.skipIf(os.name=='nt','The Docker launcher is a POSIX shell script')
    def test_docker_launcher_mounts_current_path_exactly(self):
        folder=self.root/'dati, con "virgolette"';folder.mkdir();folder=folder.resolve()
        binaries=self.root/'bin';binaries.mkdir();capture=self.root/'args.json'
        docker=binaries/'docker'
        docker.write_text('#!'+sys.executable+'\nimport json,os,sys\nopen(os.environ["CAPTURE"],"w").write(json.dumps(sys.argv[1:]))\n');docker.chmod(0o755)
        env={**os.environ,'PATH':str(binaries)+os.pathsep+os.environ['PATH'],'CAPTURE':str(capture)}
        result=subprocess.run(['bash',str(ROOT/'scripts/ape-docker.sh'),'stats','--input',str(folder/'data.xlsx')],cwd=folder,env=env,text=True,capture_output=True)
        self.assertEqual(result.returncode,0,result.stderr)
        args=json.loads(capture.read_text());mount=args[args.index('--mount')+1]
        fields=next(csv.reader([mount]));self.assertIn('source='+str(folder),fields);self.assertIn('target='+str(folder),fields)
        self.assertEqual(args[args.index('--workdir')+1],str(folder));self.assertIn('--network',args);self.assertNotIn('-it',args)


@unittest.skipUnless(os.environ.get('APE_TEST_PACKAGE'),'Set APE_TEST_PACKAGE to an extracted native bundle')
class FrozenDistribution(unittest.TestCase):
    def test_offline_portable_and_installable_without_python_in_path(self):
        with tempfile.TemporaryDirectory() as directory:
            root=Path(directory);bundle=root/'portable package with spaces';shutil.copytree(os.environ['APE_TEST_PACKAGE'],bundle,symlinks=True)
            env={**os.environ,'PATH':'/no-python-or-compiler','PYTHONHOME':'/not-a-python-home','PYTHONPATH':'/not-a-python-path'};env.pop('APE_IMPORTER',None)
            for path in fixtures(root):
                result=subprocess.run([str(bundle/('ape.exe' if os.name=='nt' else 'ape')),'stats','--input',str(path),'--format','json'],env=env,text=True,capture_output=True)
                self.assertEqual(result.returncode,0,path.name+': '+result.stderr);self.assertEqual(json.loads(result.stdout)[0]['total_cost'],12.5)
            if os.name=='nt':return  # portable package only
            prefix=root/'installation prefix'
            subprocess.run(['/bin/bash',str(bundle/'install.sh'),'--prefix',str(prefix)],check=True,capture_output=True)
            command=prefix/'bin/ape'
            result=subprocess.run([str(command),'stats','--input',str(root/'data.xlsx'),'--format','json'],env=env,text=True,capture_output=True)
            self.assertEqual(result.returncode,0,result.stderr)
            self.assertEqual(json.loads(result.stdout)[0]['visits'],1)
            repeated=subprocess.run(['/bin/bash',str(bundle/'install.sh'),'--prefix',str(prefix)],capture_output=True)
            self.assertEqual(repeated.returncode,0)

if __name__=='__main__':unittest.main()
