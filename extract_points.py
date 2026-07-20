#!/usr/bin/env python3
"""Backward-compatible entry point; see scripts/extract_points.py. """
from pathlib import Path
import runpy
import sys

script = Path(__file__).resolve().parent / "scripts" / "extract_points.py"
sys.argv[0] = str(script)
runpy.run_path(str(script), run_name="__main__")
