# Rebuild both surface layers on existing Toon graphs.
from pathlib import Path
import runpy
runpy.run_path(str(Path(__file__).with_name('upgrade_hair.py')),run_name='__main__')
