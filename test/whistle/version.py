"""Standard OTA enables offline speech without changing slot/storage policy."""
import configparser
import os
from pathlib import Path
import runpy
import unittest
from unittest.mock import patch
ROOT=Path(__file__).resolve().parents[2]
VERSION=runpy.run_path(str(ROOT/'scripts/git_branch.py'))
class Version(unittest.TestCase):
    def test_standard_ota_configuration(self):
        cfg=configparser.ConfigParser(interpolation=None);cfg.read(ROOT/'platformio.ini')
        self.assertEqual(cfg['platformio']['default_envs'],'sticky')
        for section in ('crosssmudge','crossink'):
            self.assertEqual(cfg[section]['version'],'2.0.13')
        self.assertEqual(cfg['env:sticky']['build_src_flags'],'-DCROSSCUB_WHISTLE=1')
        self.assertIn('Microphone=symlink://freeink-sdk/libs/hardware/Microphone',cfg['env:sticky']['lib_deps'])
        self.assertNotIn('Whistle',cfg['env:sticky']['lib_ignore'])
        self.assertEqual(cfg['base']['board_build.partitions'],'partitions.csv')
        self.assertEqual(cfg['base']['board_upload.maximum_size'],'6553600')
    def test_standard_version_rejects_retired_experimental_alias(self):
        keys=['CROSSSMUDGE_RELEASE_VERSION','CROSSINK_RELEASE_VERSION','CROSSSMUDGE_RC_HASH','CROSSINK_RC_HASH']
        with patch.dict(os.environ,{k:'' for k in keys}):
            self.assertEqual(VERSION['get_hardware_version'](str(ROOT),'sticky'),'2.0.13-sticky')
            with self.assertRaises(ValueError):VERSION['get_hardware_version'](str(ROOT),'sticky-whistle')
        with patch.dict(os.environ,{**{k:'' for k in keys},'CROSSSMUDGE_RELEASE_VERSION':'2.0.8'}):
            self.assertEqual(VERSION['get_hardware_version'](str(ROOT),'sticky'),'2.0.8-sticky')
if __name__=='__main__':unittest.main()
