"""Compare all 45 frames and timings against the existing independent oracle."""
from pathlib import Path
import sys
import tempfile
from p51_color_animation import test

if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as temp:
        for options in (('-tiles', '2x2'), ('-aom-params', 'film-grain-test=1'), ('-aq-mode', '1')):
            for index in range(3):
                test(index, Path(temp), Path(sys.argv[1]).resolve(), size=(256, 256), options=options)
                print(options, index, 'PASS', flush=True)
