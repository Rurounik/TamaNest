"""Retain the older command name. The M!X transport changed in R23."""
from pathlib import Path
import sys
from mix_r23 import launch

if __name__=='__main__':
    if len(sys.argv)<2: sys.exit('Pass personal M!X images, 20th Anniversary first.')
    launch([Path(p).resolve() for p in sys.argv[1:]])
