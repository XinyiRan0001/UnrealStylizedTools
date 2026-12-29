# Update the shared Toon graph while preserving instance overrides.
from pathlib import Path
import runpy
runpy.run_path(str(Path(__file__).with_name('upgrade_hair.py')),run_name='__main__')
