"""Exercise the viewer and optionally the installed-format COM entry point without registration."""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import zlib


def chunk(name, data):
    return struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))


def large_png():
    # An independently compressed, non-private drawing-sized raster. One
    # opaque red row followed by equivalent Up-filtered rows.
    w, h = 4784, 4822
    header = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    encoder = zlib.compressobj(1)
    data = bytearray(encoder.compress(b"\0" + b"\xff\0\0\xff" * w))
    row = b"\2" + bytes(4 * w)
    for _ in range(h - 1):
        data.extend(encoder.compress(row))
    data.extend(encoder.flush())
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) +
            chunk(b"IDAT", data) + chunk(b"IEND", b""))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("build", type=Path)
    parser.add_argument("--com", action="store_true")
    args = parser.parse_args()
    build = args.build.resolve()
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp)
        subprocess.run([build / "professional_tests", folder], check=True)
        (folder / "test.PNG").write_bytes(large_png())
        for ext in "PSD PSB EXR HDR TGA DPX CIN PNG".split():
            path = folder / ("test." + ext)
            expected = "4784x4822" if ext == "PNG" else "2x1"
            result = subprocess.check_output([build / "compatibility_probe", path], text=True).split("\t")
            if result[0] != expected or not result[2].startswith(ext + ":"):
                raise ValueError((ext, result))
            if not args.com:
                continue
            for edge in (96, 256, 512):
                out = folder / (ext + str(edge) + ".bgra")
                item = json.loads(subprocess.check_output([
                    build / "thumbnail_com_probe.exe", build / "ClassicPhotoThumbnail.dll",
                    path, str(edge), out], timeout=30))
                pixels = b"\x00\x00\xff\xff\xff\x00\x00\xff"
                size = (2, 1)
                if ext == "PNG":
                    size = ((4784 * edge + 2411) // 4822, edge)
                    pixels = pixels[:4] * (size[0] * size[1])
                if (item["status"] != "PASS" or (item["width"], item["height"]) != size
                        or out.read_bytes() != pixels):
                    raise ValueError((ext, edge, item))
                print(ext, edge, item["milliseconds"], "ms, BGRA PASS")


if __name__ == "__main__":
    main()
