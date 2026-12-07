"""Exercise the actual container with host absolute paths in a mounted directory."""
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import tempfile
ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('ape_fixtures',ROOT/'tests/test_distribution.py')
module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
with tempfile.TemporaryDirectory(prefix='ape docker, data ') as temporary:
    directory=Path(temporary)
    for source in module.fixtures(directory):
        result=subprocess.run(['bash',str(ROOT/'scripts/ape-docker.sh'),'stats','--input',str(source),'--format','json'],cwd=directory,text=True,capture_output=True)
        if result.returncode:raise RuntimeError(source.name+': '+result.stderr)
        assert json.loads(result.stdout)[0]['total_cost']==12.5
    source=directory/'data.xlsx'
    result=subprocess.run(['bash',str(ROOT/'scripts/ape-docker.sh')],input=str(source)+'\n\n',cwd=directory,text=True,capture_output=True)
    assert result.returncode==0,result.stderr
    assert 'Locale, Uno' in result.stdout
    print('Docker: all formats and absolute-path wizard passed')
