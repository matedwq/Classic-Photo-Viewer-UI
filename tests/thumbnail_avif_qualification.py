"""P7 AVIF thmb: real AV1, two independent decoders, exact alpha/area oracle.

Large masters are valid flat grids of real coded tiles. No primary payload is
replaced with a dummy header. The fixture isolates thumbnail admission and
selection; it is not a representative-photo speed benchmark.
"""
import argparse
import copy
import math
from pathlib import Path
import re
import struct
import subprocess

from avif_direct_qualification import container_parts, obus
from avif_raster_qualification import (clap, direct_item, file_bytes, grid_item,
                                      mirror, rotation, transform_reference)
from thumbnail_fixture_common import Qualification, area_rgba, sha


POSITIVE_IDS = (
    "avif-primary-fallback", "avif-24mp-thumbnail", "avif-48mp-thumbnail",
    "avif-smallest-thumbnail", "avif-next-size-thumbnail", "avif-rotated-thumbnail",
    "avif-rotated-mirrored-thumbnail", "avif-cropped-thumbnail", "avif-alpha-thumbnail",
    "avif-alpha-rotated-thumbnail", "avif-10bit-thumbnail", "avif-12bit-thumbnail",
    "avif-duplicate-preview-fallback", "avif-broken-preview-fallback",
    "avif-essential-preview-fallback", "avif-alpha-preview-fallback",
    "avif-nonessential-preview")
NEGATIVE_IDS = (
    "avif-reject-primary-budget", "avif-reject-too-small", "avif-reject-aspect",
    "avif-reject-reversed", "avif-reject-duplicate", "avif-reject-preview-cycle",
    "avif-reject-unknown-reference", "avif-reject-hidden-primary", "avif-reject-wrong-ispe",
    "avif-reject-icc", "avif-reject-transform-order", "avif-reject-alpha-geometry",
    "avif-reject-missing-primary", "avif-reject-sequence-brand")


def encoded(ffmpeg, root, width, height, depth=8, opacity=False):
    name = f"av1-{width}x{height}-{depth}" + ("-alpha" if opacity else "")
    maximum = (1 << depth) - 1
    levels = (maximum, 0, maximum // 2, maximum // 4) if opacity else (0, maximum // 3, 2 * maximum // 3, maximum)
    samples = [levels[(x >= width // 2) + 2 * (y >= height // 2)]
               for y in range(height) for x in range(width)]
    raw = bytes(samples) if depth == 8 else struct.pack("<" + "H" * len(samples), *samples)
    source, avif = root / (name + ".input.gray"), root / (name + ".source.avif")
    source.write_bytes(raw)
    pixel_format = "gray" if depth == 8 else f"gray{depth}le"
    command = [ffmpeg, "-v", "error", "-y", "-f", "rawvideo", "-pixel_format", pixel_format,
               "-video_size", f"{width}x{height}", "-framerate", "1", "-i", str(source),
               "-frames:v", "1", "-c:v", "libaom-av1", "-pix_fmt", pixel_format, "-color_range", "pc",
               "-still-picture", "1", "-cpu-used", "8", "-threads", "1", "-crf", "0", "-b:v", "0", str(avif)]
    run = subprocess.run(command, capture_output=True, text=True, timeout=90)
    (root / (name + ".encode.log")).write_text(run.stdout + run.stderr)
    run.check_returncode()
    decoded = []
    proof = dict(file=avif.name, sha256=sha(avif.read_bytes()), input_file=source.name,
                 input_sha256=sha(raw), width=width, height=height, depth=depth, full_range=True,
                 monochrome=True, decoders=[])
    for decoder in ("libdav1d", "libaom-av1"):
        target = root / (name + "." + decoder + ".gray")
        subprocess.run([ffmpeg, "-v", "error", "-y", "-c:v", decoder, "-i", str(avif),
                        "-frames:v", "1", "-pix_fmt", pixel_format, "-f", "rawvideo", str(target)],
                       check=True, timeout=45)
        decoded.append(target.read_bytes())
        proof["decoders"].append(dict(name=decoder, file=target.name, sha256=sha(decoded[-1])))
    assert decoded[0] == decoded[1] == raw, "real lossless AV1 dual-decoder plane proof"
    trace = subprocess.run([ffmpeg, "-v", "verbose", "-i", str(avif), "-c", "copy", "-bsf:v", "trace_headers",
                            "-frames:v", "1", "-f", "null", "-"], capture_output=True, text=True, timeout=30)
    trace.check_returncode()
    assert re.search(r"mono_chrome\s+[^\n]*=\s*1\s*$", trace.stderr, re.M)
    assert re.search(r"color_range\s+[^\n]*=\s*1\s*$", trace.stderr, re.M)
    trace_file = root / (name + ".trace.txt")
    trace_file.write_text(trace.stdout + trace.stderr)
    proof.update(trace_file=trace_file.name, trace_sha256=sha(trace_file.read_bytes()))
    config, color, payload = container_parts(avif.read_bytes())
    assert color == (2, 2, 2, 1)
    rgba = bytes(c for value in samples for c in (*([(value * 255 + maximum // 2) // maximum] * 3), 255))
    raster = dict(width=width, height=height, depth=depth, mono=1, sx=1, sy=1, location=0, planes=[samples])
    proof.update(obu_sha256=sha(payload), rgba_sha256=sha(rgba))
    return dict(config=config, nclx=color, payload=payload, raster=raster, rgba=rgba, original=avif.read_bytes(), proof=proof)


def image(source, transforms=(), alpha=None):
    raster = source["raster"]
    rgba = bytearray(source["rgba"])
    if alpha is not None:
        assert (alpha["raster"]["width"], alpha["raster"]["height"]) == (raster["width"], raster["height"])
        maximum = (1 << alpha["raster"]["depth"]) - 1
        for i, value in enumerate(alpha["raster"]["planes"][0]):
            rgba[4 * i + 3] = (value * 255 + maximum // 2) // maximum
    # This matrix oracle only moves four-byte tuples; it is independent of
    # whether those tuples name RGBA or BGRA channels.
    return transform_reference((raster["width"], raster["height"], bytes(rgba)), transforms)


def graph(primary, previews=(), master_transforms=(), preview_transforms=(), alpha=None, preview_alpha=None):
    items = [direct_item(primary, 1, transforms=master_transforms)]
    refs = []
    for i, source in enumerate(previews, 3):
        items.append(direct_item(source, i, transforms=preview_transforms))
        refs.append((b"thmb", i, [1]))
    if alpha is not None:
        items.append(direct_item(alpha, 10, alpha=True))
        refs.append((b"auxl", 10, [1]))
    if preview_alpha is not None:
        assert len(previews) == 1
        items.append(direct_item(preview_alpha, 11, alpha=True))
        refs.append((b"auxl", 11, [3]))
    return items, refs


def large(tile, previews, width=8000, height=6000, transforms=()):
    tw, th = tile["raster"]["width"], tile["raster"]["height"]
    rows, columns = math.ceil(height / th), math.ceil(width / tw)
    items = [grid_item(1, rows, columns, width, height, tile["raster"], transforms=transforms), direct_item(tile, 2)]
    refs = [(b"dimg", 1, [2] * (rows * columns))]
    for i, source in enumerate(previews, 3):
        items.append(direct_item(source, i, transforms=transforms))
        refs.append((b"thmb", i, [1]))
    return items, refs


def broken(source):
    result = copy.deepcopy(source)
    rows = obus(source["payload"])
    assert rows[-1][0] == 6
    _, start, payload, _ = rows[-1]
    # Preserve complete framing and the displayed-keyframe prefix while
    # removing the real entropy body; optional decode must fail and be charged.
    result["payload"] = source["payload"][:start] + b"\x32\x04" + source["payload"][payload:payload + 4]
    return result


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--probe", required=True);parser.add_argument("--ffmpeg", required=True);parser.add_argument("--out", required=True)
    args = parser.parse_args()
    q = Qualification(args.probe, args.out, "avif", "real lossless libaom AV1 + exact libdav1d/libaom plane agreement + independent transform/alpha + Fraction area")
    q.manifest["ffmpeg_version"] = subprocess.check_output([args.ffmpeg, "-version"], text=True).splitlines()[0]
    sizes = ((128, 96), (384, 256), (384, 288), (192, 144), (96, 72))
    sources = {size: encoded(args.ffmpeg, q.out, *size) for size in sizes}
    tile, p24, p48, small, tiny = [sources[size] for size in sizes]
    alpha_main = encoded(args.ffmpeg, q.out, 384, 288, opacity=True)
    alpha_preview = encoded(args.ffmpeg, q.out, 192, 144, opacity=True)
    deep = {depth: (encoded(args.ffmpeg, q.out, 384, 288, depth), encoded(args.ffmpeg, q.out, 192, 144, depth)) for depth in (10, 12)}
    all_sources = [*sources.values(), alpha_main, alpha_preview, *(s for pair in deep.values() for s in pair)]
    q.manifest["encoded_sources"] = [source["proof"] for source in all_sources]
    cache = {}
    def positive(name, pair, source, edge=128, transforms=(), alpha=None, path="avif-thumbnail-item"):
        width, height, rgba = image(source, transforms, alpha)
        key = (width, height, sha(rgba), edge)
        if key not in cache:
            cache[key] = area_rgba(rgba, width, height, edge)
        w, h, expected = cache[key]
        row = q.expected(name, ".avif", file_bytes(*pair), edge, w, h, expected, path)
        if path == "avif-thumbnail-item":
            assert row["native_metadata"]["decoded_width"] == width and row["native_metadata"]["decoded_height"] == height
        return row
    positive(POSITIVE_IDS[0], graph(p48), p48, path="bmff-native-primary")
    positive(POSITIVE_IDS[1], large(tile, [p24], 6000, 4000), p24)
    positive(POSITIVE_IDS[2], large(tile, [p48]), p48, 256)
    positive(POSITIVE_IDS[3], large(tile, [p48, small]), small)
    positive(POSITIVE_IDS[4], large(tile, [p48, small]), p48, 256)
    transforms = (rotation(1),)
    positive(POSITIVE_IDS[5], large(tile, [small], transforms=transforms), small, transforms=transforms)
    transforms = (rotation(1), mirror(1))
    positive(POSITIVE_IDS[6], large(tile, [small], transforms=transforms), small, transforms=transforms)
    master_crop, preview_crop = (clap(384, 288, 360, 270),), (clap(192, 144, 180, 135),)
    positive(POSITIVE_IDS[7], graph(p48, [small], master_crop, preview_crop), small, transforms=preview_crop)
    positive(POSITIVE_IDS[8], graph(p48, [small], alpha=alpha_main, preview_alpha=alpha_preview), small, alpha=alpha_preview)
    transforms = (rotation(1), mirror(0))
    positive(POSITIVE_IDS[9], graph(p48, [small], transforms, transforms, alpha_main, alpha_preview), small, transforms=transforms, alpha=alpha_preview)
    for depth, name in ((10, POSITIVE_IDS[10]), (12, POSITIVE_IDS[11])):
        master, preview = deep[depth]
        positive(name, graph(master, [preview]), preview)
    pair = graph(small, [tiny]);pair[1].append((b"thmb", 3, [1]))
    positive(POSITIVE_IDS[12], pair, small, 64, path="bmff-native-primary")
    row = positive(POSITIVE_IDS[13], graph(small, [broken(tiny)]), small, 64, path="bmff-native-primary")
    assert row["native_metadata"]["admitted_work_pixels"] > 192 * 144
    pair = graph(small, [tiny]);pair[0][1]["properties"].append((b"zzzz", b"x", True))
    positive(POSITIVE_IDS[14], pair, small, 64, path="bmff-native-primary")
    positive(POSITIVE_IDS[15], graph(p48, [small], alpha=alpha_main), p48, 128, alpha=alpha_main, path="bmff-native-primary")
    pair = graph(p48, [small]);pair[0][1]["properties"].append((b"zzzz", b"x", False))
    positive(POSITIVE_IDS[16], pair, small)
    q.negative(NEGATIVE_IDS[0], ".avif", file_bytes(*large(tile, [])))
    q.negative(NEGATIVE_IDS[1], ".avif", file_bytes(*large(tile, [small])), edge=1024)
    q.negative(NEGATIVE_IDS[2], ".avif", file_bytes(*large(tile, [p24])))
    for name, change in (
        (NEGATIVE_IDS[3], lambda items, refs: refs.__setitem__(1, (b"thmb", 1, [3]))),
        (NEGATIVE_IDS[4], lambda items, refs: refs.append((b"thmb", 3, [1]))),
        (NEGATIVE_IDS[5], lambda items, refs: refs.append((b"dimg", 3, [3]))),
        (NEGATIVE_IDS[6], lambda items, refs: refs.append((b"zzzz", 3, [1]))),
        (NEGATIVE_IDS[7], lambda items, refs: items[0].update(hidden=True)),
        (NEGATIVE_IDS[8], lambda items, refs: items[2]["properties"].__setitem__(0, (b"ispe", b"\0" * 4 + struct.pack(">II", 385, 288), False))),
        (NEGATIVE_IDS[9], lambda items, refs: items[2]["properties"].append((b"colr", b"prof" + bytes(128), False))),
        (NEGATIVE_IDS[10], lambda items, refs: items[2]["properties"].extend((mirror(0), rotation(1)))),
    ):
        items, refs = large(tile, [p48]);change(items, refs)
        q.negative(name, ".avif", file_bytes(items, refs))
    items, refs = large(tile, [p48]);items.append(direct_item(alpha_preview, 10, alpha=True));refs.append((b"auxl", 10, [3]))
    q.negative(NEGATIVE_IDS[11], ".avif", file_bytes(items, refs))
    q.negative(NEGATIVE_IDS[12], ".avif", file_bytes(*large(tile, [p48]), primary=99))
    sequence = file_bytes(*large(tile, [p48])).replace(b"avif", b"avis", 1)
    q.negative(NEGATIVE_IDS[13], ".avif", sequence)
    assert tuple(row["id"] for row in q.manifest["rows"]) == POSITIVE_IDS
    assert tuple(row["id"] for row in q.manifest["negative_rows"]) == NEGATIVE_IDS
    q.finish(len(POSITIVE_IDS), len(NEGATIVE_IDS))
    print(f"Thumbnail AVIF qualification: {len(POSITIVE_IDS)} positive / {len(NEGATIVE_IDS)} negative PASS", flush=True)


if __name__ == "__main__":
    main()
