"""Give the page a network: the same numbers in half the room.

    python train/ship.py runs/first/060.net 060
"""

import sys
from pathlib import Path

import numpy as np

numbers = np.fromfile(sys.argv[1], "<f4")
to = Path(__file__).parents[1] / "web" / "public" / "nets" / f"{sys.argv[2]}.bin"
to.parent.mkdir(parents=True, exist_ok=True)
numbers.astype("<f2").tofile(to)
print(to, to.stat().st_size)
