import os
from pathlib import Path
import runpy
import unittest
import tempfile
from unittest.mock import patch
ROOT=Path(__file__).resolve().parents[2]
VERSION=runpy.run_path(str(ROOT/'scripts/git_branch.py'))
class Env(dict):
    def GetProjectOption(self,key):return self.get(key)
    def Append(self,**values):
        for key,value in values.items():self.setdefault(key,[]).extend(value)
class Version(unittest.TestCase):
    def test_variation_artifact_never_uses_standard_alias(self):
        rename=runpy.run_path(str(ROOT/'scripts/rename_firmware.py'))['rename_firmware']
        with tempfile.TemporaryDirectory(dir=ROOT/'test/whistle') as d:
            d=Path(d);source=d/'firmware.bin';source.write_bytes(b'naming fixture only, not firmware')
            env=Env(PROJECT_DIR=str(ROOT),PIOENV='sticky-whistle',custom_firmware_device_type='sticky')
            rename([], [source], env)
            self.assertTrue((d/'crosscub-sticky-whistle-experimental.bin').is_file(),'opt-in build needs a distinct artifact alias')
            self.assertEqual((d/'crosscub-sticky-whistle-experimental.bin').read_bytes(),source.read_bytes())
            self.assertFalse((d/'crosscub-sticky.bin').exists())
    def test_optin_version_is_distinct_and_standard_unchanged(self):
        with patch.dict(os.environ,{'CROSSSMUDGE_RELEASE_VERSION':'','CROSSINK_RELEASE_VERSION':'','CROSSSMUDGE_RC_HASH':'','CROSSINK_RC_HASH':''}):
            env=Env(PROJECT_DIR=str(ROOT),PIOENV='sticky-whistle')
            VERSION['inject_version'](env)
            definitions=dict(x for x in env.get('CPPDEFINES',[]) if isinstance(x,tuple))
            self.assertEqual(definitions.get('CROSSINK_VERSION'),'\\"2.0.0-whistle-sticky\\"')
            self.assertEqual(VERSION['get_hardware_version'](str(ROOT),'sticky'),'2.0.0-sticky')
    def test_variation_cannot_become_standard_release_or_rc(self):
        keys=['CROSSSMUDGE_RELEASE_VERSION','CROSSINK_RELEASE_VERSION','CROSSSMUDGE_RC_HASH','CROSSINK_RC_HASH']
        for key in keys:
            values={k:'' for k in keys};values[key]='9.9.9'
            with patch.dict(os.environ,values):
                with self.assertRaises(ValueError):VERSION['get_hardware_version'](str(ROOT),'sticky-whistle')
if __name__=='__main__':unittest.main()
