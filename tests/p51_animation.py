"""Check deterministic AVIS fixtures. FFmpeg is only an offline test tool."""
import argparse
import pathlib
import subprocess
import tempfile

def test(index, temp, probe, predictive=False):
    width, height = 32 + index % 13, 24 + index % 17
    rate, frames = (6, 10, 24, 30, 60)[index % 5], 2 + index % 7
    src = bytes((x * 3 + y * 5 + t * 37 + index) % 256
                for t in range(frames) for y in range(height) for x in range(width))
    encoded, raster = temp / 'case.avif', temp / 'decoded.bgra'
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'gray',
                    '-s', f'{width}x{height}', '-r', str(rate), '-color_range', 'pc', '-i', '-',
                    '-c:v', 'libaom-av1', '-threads', '1', '-cpu-used', '8', '-g', '12' if predictive else '1',
                    '-crf', '0', '-color_range', 'pc', '-still-picture', '0', encoded],
                   input=src, check=True)
    times = list(map(int, subprocess.check_output([probe, encoded, raster]).split()))
    if len(times) != frames or sum(times) != (frames * 1000 + rate // 2) // rate:
        raise ValueError((index, times, rate))
    if predictive:
        # At CRF 0 a predictive encode can still differ from the input
        # by one near clipped samples. Check the actual compressed stream.
        src = subprocess.check_output([
            'ffmpeg', '-v', 'error', '-i', encoded, '-map', '0:v:1',
            '-pix_fmt', 'gray', '-f', 'rawvideo', '-'])
        if len(src) != width * height * frames:
            raise ValueError('Unexpected oracle frame count')
    pixels = raster.read_bytes()
    if any(pixels[i::4] != src for i in range(3)) or pixels[3::4] != b'\xff' * len(src):
        raise ValueError(f'Frame mismatch at sample {index}')

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('probe', type=pathlib.Path)
    parser.add_argument('--predictive', action='store_true')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as folder:
        for i in range(100):
            test(i, pathlib.Path(folder), args.probe.resolve(), args.predictive)
    print(100, 'predictive' if args.predictive else 'independent', 'AVIS sequences, BGRA and timing PASS')
