"""Generate independent inputs for JPEG reconstruction tests only."""
import random
import sys
from pathlib import Path
from PIL import Image

root = Path(sys.argv[1])
root.mkdir(exist_ok=True)
image = Image.frombytes("RGB", (83, 65), random.Random(35).randbytes(83 * 65 * 3))
for i in range(3):
    image.save(root / f"repack{i}.jpg", quality=89, subsampling=i)
image.convert("L").save(root / "repack3.jpg", quality=89)
