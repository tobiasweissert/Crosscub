"""PlatformIO simulator-only pre-build dependency maintenance hook."""
Import('env')
import subprocess
import sys
from pathlib import Path

project = Path(env.subst('$PROJECT_DIR'))
subprocess.run([sys.executable, str(project / 'test/simulator_compat/apply_overlay.py')], check=True)
