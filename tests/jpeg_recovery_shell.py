"""Small authored JPEGs for the native viewer probe and optional Windows COM DLL."""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import tempfile


def segment(marker, data):
    return bytes((255, marker)) + struct.pack(">H", 2 + len(data)) + data


def cases():
    # One grayscale component. Each zero DC difference and EOB takes a
    # single zero bit. AC code 10 is a run of sixteen zeros.
    tables = bytes((0, 1)) + bytes(16) + bytes((16, 1, 1)) + bytes(14) + bytes((0, 240))
    head = b"\xff\xd8" + segment(219, bytes(1) + bytes([8]) * 64)
    frame = bytes((8, 0, 64, 0, 64, 1, 1, 17, 0))
    seq = head + segment(192, frame) + segment(196, tables)
    scan = segment(218, bytes((1, 1, 0, 0, 63, 0)))
    # Seven bytes contain three 8-block rows and four incomplete-row blocks.
    for name, tail in (("eof", b""), ("tem", b"\xff\xff\xff\x01"), ("soi", b"\xff\xd8")):
        yield name, seq + scan + bytes(7) + tail, 24, True
    # Two MCUs per restart interval leave four padding bits.
    data = b"".join(bytes((0, 255, 208 + i % 8)) for i in range(31))
    yield "restart", seq + segment(221, bytes((0, 2))) + scan + data + b"\x0f\xff\xd9", 64, False
    prog = head + segment(194, frame) + segment(196, tables)
    dc = segment(218, bytes((1, 1, 0, 0, 0, 0))) + bytes(8)
    ac = segment(218, bytes((1, 1, 0, 1, 5, 0))) + b"\xbf"  # ZRL exceeds band
    yield "progressive", prog + dc + ac, 64, True
    yield "reserved", prog + dc + ac + b"\xff\x04\xfe\xff", 64, True
    yield "interrupted-table", prog + dc + b"\xff\xc4\x00", 64, True
    yield "interrupted-scan", prog + dc + ac[:7], 64, True


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("build", type=Path)
    parser.add_argument("--com", action="store_true")
    args = parser.parse_args()
    build = args.build.resolve()
    with tempfile.TemporaryDirectory() as tmp:
        for name, data, rows, partial in cases():
            path = Path(tmp) / (name + ".jpg")
            path.write_bytes(data)
            for edge in (16, 64, 256):
                result = subprocess.check_output([build / "compatibility_probe", path, str(edge)], text=True)
                display, _, thumb, _ = result.split("\t")
                expected = ("partial " if partial else "") + f"64x{rows}"
                route = "jpeg-partial" if partial else ("jpeg-native" if edge >= 64 else "jpeg-reduced-idct")
                if display != expected or thumb != "JPEG:" + route:
                    raise ValueError((name, result))
                out = Path(tmp) / "result.bgra"
                if args.com:
                    cmd = [build / "thumbnail_com_probe.exe", build / "ClassicPhotoThumbnail.dll"]
                else:
                    cmd = [build / "thumbnail_decode_probe"]
                item = json.loads(subprocess.check_output([*cmd, path, str(edge), out], timeout=30))
                w = min(edge, 64)
                h = w * rows // 64
                if (item["status"] != "PASS" or (item["width"], item["height"]) != (w, h)
                        or out.read_bytes() != b"\x80\x80\x80\xff" * (w*h) or path.read_bytes() != data):
                    raise ValueError((name, edge, item))
                print(name, edge, "BGRA PASS")


if __name__ == "__main__":
    main()
