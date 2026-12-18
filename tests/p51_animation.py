"""Generate deterministic lossless AVIS fixtures with the test-only FFmpeg encoder."""
import pathlib
import subprocess
import sys
import tempfile

def test(index, temp, probe):
    width, height = 32 + index % 13, 24 + index % 17
    rate, frames = (6, 10, 24, 30, 60)[index % 5], 2 + index % 7
    src = bytes((x * 3 + y * 5 + t * 37 + index) % 256
                for t in range(frames) for y in range(height) for x in range(width))
    encoded, raster = temp / 'case.avif', temp / 'decoded.bgra'
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'gray',
                    '-s', f'{width}x{height}', '-r', str(rate), '-color_range', 'pc', '-i', '-',
                    '-c:v', 'libaom-av1', '-threads', '1', '-cpu-used', '8', '-g', '1',
                    '-crf', '0', '-color_range', 'pc', '-still-picture', '0', encoded],
                   input=src, check=True)
    times = list(map(int, subprocess.check_output([probe, encoded, raster]).split()))
    if len(times) != frames or sum(times) != (frames * 1000 + rate // 2) // rate:
        raise ValueError((index, times, rate))
    pixels = raster.read_bytes()
    if any(pixels[i::4] != src for i in range(3)) or pixels[3::4] != b'\xff' * len(src):
        raise ValueError(f'Frame mismatch at sample {index}')

if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as folder:
        for i in range(100):
            test(i, pathlib.Path(folder), sys.argv[1])
    print('100 lossless AVIS sequences, BGRA and timing PASS')
