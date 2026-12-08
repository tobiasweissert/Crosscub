import pathlib
import subprocess
import sys
import tempfile
import unittest
ROOT=pathlib.Path(__file__).resolve().parents[2]
class Preparation(unittest.TestCase):
    def test_bad_original_is_not_published(self):
        with tempfile.TemporaryDirectory(dir=ROOT/'test/whistle') as d:
            d=pathlib.Path(d);source=d/'source';source.write_bytes(b'not model weights')
            p=subprocess.run([sys.executable,str(ROOT/'scripts/prepare_whistle.py'),str(d/'out'),'--source',str(source)],capture_output=True,text=True)
            self.assertNotEqual(p.returncode,0)
            self.assertIn('SHA256 mismatch',p.stderr)
            self.assertFalse((d/'out/whistle_d4.cact').exists())
            self.assertEqual(source.read_bytes(),b'not model weights')
    def test_existing_different_model_is_never_overwritten(self):
        with tempfile.TemporaryDirectory(dir=ROOT/'test/whistle') as d:
            d=pathlib.Path(d);out=d/'whistle_d4.cact';out.write_bytes(b'owner existing model')
            p=subprocess.run([sys.executable,str(ROOT/'scripts/prepare_whistle.py'),str(d)],capture_output=True,text=True)
            self.assertNotEqual(p.returncode,0)
            self.assertIn('Refusing to overwrite',p.stderr)
            self.assertEqual(out.read_bytes(),b'owner existing model')
if __name__=='__main__':unittest.main()
