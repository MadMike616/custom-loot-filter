from pathlib import Path
import contextlib
import hashlib
import io
import json
import os
import shutil
import subprocess
import sys
import tempfile
import tomllib
import unittest
import uuid

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'src'))
from literal_lua import Reader,LuaDataError
from converter import scan_folder,convert_document,write_conversion

SIMPLE="return { rules = { { code='r01', notify='Rune: {name}' } } }"

class ConverterTests(unittest.TestCase):
    def setUp(self):
        parent=Path(os.environ.get('CONVERTER_TEST_ROOT',str(Path(tempfile.gettempdir())/'loot-filter-converter-tests')))
        parent.mkdir(parents=True,exist_ok=True)
        self.folder=parent/('case-'+uuid.uuid4().hex)
        self.folder.mkdir()
    def tearDown(self):
        pass # Retain bounded build fixtures for verification; no recursive deletes.
    def source(self,text=SIMPLE,name='Filter.lua'):
        path=self.folder/name;path.write_text(text,encoding='utf-8');return path
    def test_literals_comments_utf8_and_last_duplicate(self):
        text="--[=[ note { } ]=]\nlocal filter={rules={ {['code']='r01';notify=[=[Rune {name}]=], hide=false, hide=true} }}; return filter"
        reader=Reader(text);_,rules=reader.root()
        self.assertTrue(rules[0]['hide']);self.assertEqual(len(reader.duplicates),1)
        reader=Reader("return {rules={{code='r01',notify='\\195\\169 \\u{6F22} {name}'}}}")
        self.assertEqual(reader.root()[1][0]['notify'],'é 漢 {name}')
    def test_indexed_rule_array_and_not(self):
        _,rules=Reader("return {[1]={codes=NOT({'tsc','isc'}),hide=true}}").root()
        self.assertEqual(rules[0]['codes'],{'NOT':['tsc','isc']})
    def test_no_executable_lua(self):
        for source in ["os.execute('anything')", "return {rules={{code='r01',notify=os.execute('anything')}}}", SIMPLE+"; os.execute('anything')"]:
            with self.assertRaises((ValueError,LuaDataError)):
                Reader(source).root()
    def test_scanning_is_flat_and_compatible_only(self):
        self.source(name='A.LUA');self.source(name='B.lua');self.source('local function bad() end',name='engine.lua')
        self.source(name='ignored.txt');(self.folder/'nested').mkdir()
        (self.folder/'nested/Hidden.lua').write_text(SIMPLE)
        found,ignored=scan_folder(self.folder)
        self.assertEqual([x[0].name for x in found],['A.LUA','B.lua']);self.assertEqual([x[0] for x in ignored],['engine.lua'])
    def test_conversion_and_output_preservation(self):
        source=self.source();before=source.read_bytes()
        existing=self.folder/'Filter.toml';existing.write_text('keep')
        paths,audit=write_conversion(source)
        self.assertEqual(paths[0].name,'Filter-converted-2.toml');self.assertEqual(existing.read_text(),'keep')
        self.assertEqual(source.read_bytes(),before);self.assertEqual(audit['active_rules'],1)
        rule=tomllib.loads(paths[0].read_text())['custom-loot-filter']['rules'][0]
        self.assertEqual(rule['codes'],['r01']);self.assertEqual(rule['notify'],'Rune: {item}')
        second,_=write_conversion(source);self.assertEqual(second[0].name,'Filter-converted-3.toml')
    def test_unknown_conditions_never_broaden_rules(self):
        source=self.source("return {rules={{code='r01',future_condition=true,hide=true},{code='r02',hide=true}}}")
        output,report,audit=convert_document(source)
        self.assertEqual((audit['active_rules'],audit['inactive_rules']),(1,1))
        self.assertIn('future_condition',report)
        self.assertEqual(tomllib.loads(output)['custom-loot-filter']['rules'][0]['codes'],['r02'])
    def test_numeric_stat_layers_are_not_reinterpreted(self):
        source=self.source("return {rules={{code='rin',stat={index=83,param=4,op='>=',value=2},notify='{name}'}}}")
        output,_,audit=convert_document(source)
        self.assertEqual(audit['active_rules'],1)
        rule=tomllib.loads(output)['custom-loot-filter']['rules'][0]
        self.assertEqual(rule['stat']['83']['4'],'>= 2')
    def test_malformed_values_become_inactive(self):
        for check in ["itype=true", "ethereal='false'", "index=-1", "quality=true", "stat={index=40000,value=1,op='>='}"]:
            with self.subTest(check=check):
                _,_,audit=convert_document(self.source('return {rules={{code="r01",'+check+',hide=true}}}'))
                self.assertEqual(audit['active_rules'],0)
    def test_unsupported_ranges_not_partially_converted(self):
        source=self.source("return {rules={{code='rin',stat={{index=39,op='>=',value=10},{index=39,op='<=',value=20}},hide=true}}}")
        output,report,audit=convert_document(source)
        self.assertEqual(audit['active_rules'],0);self.assertIn('repeated stat',report)
        self.assertNotIn('[[custom-loot-filter.rules]]',output)
    def test_no_rule_number_exceptions(self):
        source=self.source('return {rules={'+','.join("{code='r01',hide=true}" for _ in range(25))+'}}')
        self.assertEqual(convert_document(source)[2]['active_rules'],25)
    def test_depth_and_sparse_limits(self):
        for source in ["return {[2]={code='r01',hide=true}}",'return '+('{'*140)+('}'*140)]:
            with self.assertRaises(ValueError):Reader(source).root()
    def test_both_original_filters(self):
        sources=[(Path(os.environ[key]),expected) for key,expected in [('CONVERTER_REGRESSION_A',(34,32,2)),('CONVERTER_REGRESSION_B',(112,94,18))] if os.environ.get(key)]
        for source,expected in sources:
            if not source.is_file():continue
            with self.subTest(source=source.name):
                output,_,audit=convert_document(source)
                self.assertEqual(tuple(audit[k] for k in ['source_rules','active_rules','inactive_rules']),expected)
                self.assertEqual(len(tomllib.loads(output)['custom-loot-filter']['rules']),expected[1])

class FrozenTests(unittest.TestCase):
    source=ConverterTests.source
    def setUp(self):
        ConverterTests.setUp(self)
        exe=os.environ.get('CONVERTER_EXE')
        if not exe or not Path(exe).is_file():self.skipTest('CONVERTER_EXE not supplied')
        self.exe=self.folder/'LootFilterConverter.exe';shutil.copy2(exe,self.exe)
    def run_exe(self,answer,cwd):
        env=os.environ.copy();env.pop('PYTHONHOME',None);env.pop('PYTHONPATH',None)
        env['PATH']=str(Path(os.environ['SystemRoot'])/'System32')
        runtime=self.folder/'runtime-temp';runtime.mkdir(exist_ok=True)
        env['TEMP']=env['TMP']=str(runtime)
        return subprocess.run([str(self.exe),'--no-pause'],input=answer,cwd=cwd,env=env,text=True,encoding='utf-8',capture_output=True,timeout=45)
    def test_numbered_menu_uses_exe_folder_not_cwd(self):
        self.source(name='A.lua');self.source(name='B.lua')
        elsewhere=self.folder/'elsewhere';elsewhere.mkdir();(elsewhere/'Outside.lua').write_text(SIMPLE)
        result=self.run_exe('99\n2\n',elsewhere)
        self.assertEqual(result.returncode,0,result.stdout+result.stderr)
        self.assertIn('1. A.lua',result.stdout);self.assertIn('2. B.lua',result.stdout)
        self.assertNotIn('Outside.lua',result.stdout)
        self.assertTrue((self.folder/'B.toml').is_file());self.assertFalse((elsewhere/'B.toml').exists())
    def test_no_filters_and_exit_are_clean(self):
        result=self.run_exe('',self.folder);self.assertEqual(result.returncode,0,result.stderr)
        self.assertIn('No compatible',result.stdout)
        self.source();result=self.run_exe('0\n',self.folder)
        self.assertEqual(result.returncode,0);self.assertFalse(list(self.folder.glob('*.toml')))
    def test_unicode_source_filename(self):
        self.source(name='Crème 漢.lua')
        result=self.run_exe('1\n',self.folder)
        self.assertEqual(result.returncode,0,result.stdout+result.stderr)
        self.assertTrue((self.folder/'Crème 漢.toml').is_file())
    def test_both_original_filters_through_exe(self):
        sources=[Path(os.environ[key]) for key in ['CONVERTER_REGRESSION_A','CONVERTER_REGRESSION_B'] if os.environ.get(key)]
        if len(sources)!=2 or not all(path.is_file() for path in sources):self.skipTest('Original regression inputs unavailable')
        for name,path in zip(['A.lua','B.lua'],sources):shutil.copy2(path,self.folder/name)
        before={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in self.folder.glob('*.lua')}
        for answer,name,expected in [('1\n','A',32),('2\n','B',94)]:
            result=self.run_exe(answer,self.folder)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)
            audit=json.loads((self.folder/(name+'.audit.json')).read_text(encoding='utf-8'))
            self.assertEqual(audit['active_rules'],expected)
        self.assertEqual(before,{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in self.folder.glob('*.lua')})

if __name__=='__main__':unittest.main()
