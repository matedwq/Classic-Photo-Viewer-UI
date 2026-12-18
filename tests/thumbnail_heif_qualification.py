"""Real encoded HEIF thmb selection, with FFmpeg-decoded neutral-chroma oracle.

Large masters are valid flat grids of repeated real coded tiles. This isolates
preview selection and prevents a primary full-raster allocation; it is not a
photographic quality/performance benchmark or an external production decoder.
"""
import argparse
import math
from pathlib import Path
import re
import subprocess
import tempfile
from heif_direct_main10 import box, be, full, wrap_main10
from thumbnail_fixture_common import Qualification, sha


def boxes(raw):
    p = 0
    while p < len(raw):
        n = int.from_bytes(raw[p:p + 4], "big")
        assert n >= 8 and p + n <= len(raw)
        yield raw[p + 4:p + 8], raw[p + 8:p + n]
        p += n
    assert p == len(raw)


def get(raw, type):
    values = [v for t, v in boxes(raw) if t == type]
    assert len(values) == 1
    return values[0]


def parts(raw):
    props = get(get(get(raw, b"meta")[4:], b"iprp"), b"ipco")
    return get(props, b"hvcC"), get(raw, b"mdat")


def encoded(ffmpeg, root, width, height):
    name = f"hevc-{width}x{height}"
    raw, stream, reference = [root / (name + ext) for ext in (".input.yuv", ".hevc", ".reference.yuv")]
    y = bytes(40 + 45 * (x >= width // 2) + 90 * (row >= height // 2)
              for row in range(height) for x in range(width))
    frame = y + bytes((128,)) * (width * height // 2)
    raw.write_bytes(frame * 2)
    params = "pools=none:frame-threads=1:keyint=2:min-keyint=1:bframes=0:rc-lookahead=0:open-gop=0:scenecut=0:qp=22:ipratio=1:aq-mode=0:cutree=0:ctu=64:min-cu-size=8:wpp=0:tskip=0:repeat-headers=1:info=0:sao=0:colorprim=bt709:transfer=bt709:colormatrix=bt709:range=limited:chromaloc=0"
    command = [ffmpeg, "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "yuv420p", "-s", f"{width}x{height}",
               "-r", "1", "-i", str(raw), "-frames:v", "2", "-c:v", "libx265", "-profile:v", "main", "-preset", "ultrafast",
               "-x265-params", params, "-f", "hevc", str(stream)]
    run = subprocess.run(command, capture_output=True, text=True, timeout=60)
    (root / (name + ".encode.log")).write_text(run.stdout + run.stderr)
    run.check_returncode()
    wrapped = wrap_main10(stream.read_bytes(), width, height, 8)
    subprocess.run([ffmpeg, "-v", "error", "-y", "-i", str(stream), "-frames:v", "1", "-pix_fmt", "yuv420p",
                    "-f", "rawvideo", str(reference)], check=True, timeout=30)
    trace = subprocess.run([ffmpeg, "-v", "verbose", "-i", str(stream), "-c", "copy", "-bsf:v", "trace_headers",
                            "-frames:v", "1", "-f", "null", "-"], capture_output=True, text=True, timeout=30)
    trace.check_returncode()
    (root / (name + ".trace.txt")).write_text(trace.stdout + trace.stderr)
    for field, expected in (("video_full_range_flag", 0), ("colour_primaries", 1),
                            ("transfer_characteristics", 1), ("matrix_coefficients", 1),
                            ("bit_depth_luma_minus8", 0), ("bit_depth_chroma_minus8", 0)):
        values = re.findall(r"\b" + field + r"\s+[^\n]*=\s*(\d+)\s*$", trace.stderr, re.M)
        assert values and {int(v) for v in values} == {expected}, (field, values)
    planes = reference.read_bytes()
    assert len(planes) == width * height * 3 // 2 and set(planes[width * height:]) == {128}
    rgba = bytes(c for value in planes[:width * height]
                 for c in (*([max(0, min(255, ((value - 16) * 255 + 109) // 219))] * 3), 255))
    proof = dict(file=stream.name, sha256=sha(stream.read_bytes()), input_sha256=sha(raw.read_bytes()),
                 decoded_planes_file=reference.name, decoded_planes_sha256=sha(planes),
                 trace_file=name + ".trace.txt", trace_sha256=sha((trace.stdout + trace.stderr).encode()),
                 width=width, height=height, depth=8, range="limited", chroma="proven neutral 128")
    return (*parts(wrapped), width, height, rgba, wrapped, proof)


def container(tile, previews, width, height, transforms=(), mode=""):
    rows, columns = math.ceil(height / tile[3]), math.ceil(width / tile[2])
    grid = bytes((0, 0, rows - 1, columns - 1)) + be(width, 2) + be(height, 2)
    items = [(1, b"grid", grid, width, height, None)]
    items += [(2, b"hvc1", tile[1], tile[2], tile[3], tile[0])]
    items += [(i, b"hvc1", item[1], item[2], item[3], item[0]) for i, item in enumerate(previews, 3)]
    properties, associations, infos = [], [], []
    for id, type, payload, w, h, hv in items:
        infos.append(box(b"infe", full(2, int(id != 1)) + be(id, 2) + be(0, 2) + type + b"\0"))
        own = []
        if hv is not None:
            properties.append(box(b"hvcC", hv));own.append(128 | len(properties))
        if mode == "wrong-ispe" and id == 3:
            w += 4; h += 3  # retain 4:3 aspect; native SPS/ispe must reject
        properties.append(box(b"ispe", full() + be(w, 4) + be(h, 4)));own.append(128 | len(properties))
        properties.append(box(b"pixi", full() + bytes((3, 8, 8, 8))));own.append(len(properties))
        if id == 1 or id >= 3:
            for kind, value in transforms:
                properties.append(box(kind, bytes((value,))));own.append(128 | len(properties))
        if id == 3 and mode == "icc":
            properties.append(box(b"colr", b"prof" + bytes(128)));own.append(len(properties))
        associations.append(be(id, 2) + bytes((len(own), *own)))
    def ref(type, source, targets):
        return box(type, be(source, 2) + be(len(targets), 2) + b"".join(be(t, 2) for t in targets))
    refs = ref(b"dimg", 1, [2] * (rows * columns))
    for id in range(3, 3 + len(previews)):
        refs += ref(b"thmb", 1, [id]) if mode == "reversed" else ref(b"thmb", id, [1])
        if mode == "duplicate":
            refs += ref(b"thmb", id, [1])
        if mode == "unknown-reference":
            refs += ref(b"zzzz", id, [1])
    ft = box(b"ftyp", b"heic" + be(0, 4) + b"mif1heic")
    handler = box(b"hdlr", full() + be(0, 4) + b"pict" + bytes(12) + b"\0")
    info = box(b"iinf", full() + be(len(items), 2) + b"".join(infos))
    iprp = box(b"iprp", box(b"ipco", b"".join(properties)) + box(b"ipma", full() + be(len(items), 4) + b"".join(associations)))
    def meta(offset):
        entries = b""
        for id, type, payload, w, h, hv in items:
            entries += be(id, 2) + be(0, 2) + be(1, 2) + be(offset, 4) + be(len(payload), 4)
            offset += len(payload)
        loc = box(b"iloc", full() + b"\x44\x00" + be(len(items), 2) + entries)
        return box(b"meta", full() + handler + box(b"pitm", full() + be(1, 2)) + loc + info + iprp + box(b"iref", full() + refs))
    metadata = meta(len(ft) + len(meta(0)) + 8)
    return ft + metadata + box(b"mdat", b"".join(item[2] for item in items))


def transformed(rgba, width, height, transforms):
    rows = [[rgba[4 * (y * width + x):4 * (y * width + x + 1)] for x in range(width)] for y in range(height)]
    for kind, value in transforms:
        if kind == b"irot":
            for _ in range(value):
                rows = [list(row) for row in zip(*rows)][::-1]
        elif kind == b"imir":
            rows = rows[::-1] if value == 0 else [row[::-1] for row in rows]
    return len(rows[0]), len(rows), b"".join(pixel for row in rows for pixel in row)


def main():
    p = argparse.ArgumentParser();p.add_argument("--probe", required=True);p.add_argument("--ffmpeg", required=True);p.add_argument("--out", required=True)
    args = p.parse_args()
    q = Qualification(args.probe, args.out, "heif", "real libx265 NALs + independent FFmpeg YUV + neutral-chroma H.273 + Fraction area")
    q.manifest["ffmpeg_version"] = subprocess.check_output([args.ffmpeg, "-version"], text=True).splitlines()[0]
    sources = {size: encoded(args.ffmpeg, q.out, *size) for size in ((128, 96), (384, 256), (384, 288), (192, 144))}
    q.manifest["encoded_sources"] = [value[-1] for value in sources.values()]
    tile, p24, p48, small = [sources[size] for size in ((128, 96), (384, 256), (384, 288), (192, 144))]
    q.positive("heif-primary-fallback", ".heif", p48[5], p48[2], p48[3], p48[4], 128, "bmff-native-primary")
    q.positive("heif-24mp-thumbnail", ".heic", container(tile, [p24], 6000, 4000), p24[2], p24[3], p24[4], 128, "heif-thumbnail-item")
    q.positive("heif-48mp-thumbnail", ".heic", container(tile, [p48], 8000, 6000), p48[2], p48[3], p48[4], 256, "heif-thumbnail-item")
    q.positive("heif-smallest-thumbnail", ".heic", container(tile, [p48, small], 8000, 6000), small[2], small[3], small[4], 128, "heif-thumbnail-item")
    for name, operations in (("rotated", ((b"irot", 1),)), ("rotated-mirrored", ((b"irot", 1), (b"imir", 1)))):
        w, h, rgba = transformed(small[4], small[2], small[3], operations)
        q.positive("heif-" + name, ".heic", container(tile, [p48, small], 8000, 6000, operations), w, h, rgba, 128, "heif-thumbnail-item")
    decoded_sizes = ((384, 288), (384, 256), (384, 288), (192, 144), (144, 192), (144, 192))
    for row, size in zip(q.manifest["rows"], decoded_sizes, strict=True):
        metadata = row["native_metadata"]
        assert (metadata["decoded_width"], metadata["decoded_height"]) == size
        assert metadata["admitted_work_pixels"] == size[0] * size[1]
        if row["id"] != "heif-primary-fallback":
            assert metadata["source_width"] * metadata["source_height"] in (24_000_000, 48_000_000)
    for mode in ("reversed", "duplicate", "unknown-reference", "wrong-ispe", "icc"):
        q.negative("heif-reject-" + mode, ".heic", container(tile, [p48], 8000, 6000, mode=mode))
    q.negative("heif-reject-too-small", ".heic", container(tile, [small], 8000, 6000), edge=1024)
    q.negative("heif-reject-aspect", ".heic", container(tile, [p24], 8000, 6000))
    q.negative("heif-reject-primary-budget", ".heic", container(tile, [], 8000, 6000))
    # A large shell slot may receive the largest near-size preview,
    # without upscaling or touching the over-budget 48MP primary.
    with tempfile.TemporaryDirectory() as temp:
        near = Qualification(args.probe, temp, "heif", q.manifest["reference_kind"])
        near.positive("heif-near", ".heic", container(tile, [small, p48], 8000, 6000),
                      p48[2], p48[3], p48[4], 512, "heif-thumbnail-item")
        near.negative("heif-below-threshold", ".heic", container(tile, [p48], 8000, 6000), edge=513)
        near.finish(1, 1)
    q.finish(6, 8)
    print("Thumbnail HEIF qualification: 6 positive / 8 negative PASS", flush=True)


if __name__ == "__main__":
    main()
