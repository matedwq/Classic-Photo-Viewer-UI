"""P7 basic formats: independently authored pixels, Pillow encoding, Fraction oracle.

No WIC/production decoder is used for the reference. These are functional
qualification fixtures, not a representative-photo speed benchmark.
"""
import argparse
import hashlib
import io
import struct
import zlib
from PIL import Image, TiffImagePlugin, __version__ as pillow_version
from thumbnail_fixture_common import Qualification, area_rgba, sha


def encode(image, format, **options):
    output = io.BytesIO()
    image.save(output, format=format, **options)
    return output.getvalue()


def require_bigtiff(data, expected_size):
    """Prove encoder capability; older Pillow may ignore big_tiff=True."""
    def require(value):
        if not value:
            raise RuntimeError(f"Pillow {pillow_version} did not emit the required valid BigTIFF "
                               "header/64-bit IFD; install a BigTIFF-capable Pillow "
                               "(locally qualified with 13.0.0)")
    require(len(data) >= 32 and data[:2] in (b"II", b"MM"))
    order = "<" if data[:2] == b"II" else ">"
    magic, offset_bytes, reserved, first_ifd = struct.unpack_from(order + "HHHQ", data, 2)
    require(magic == 43 and offset_bytes == 8 and reserved == 0)
    require(16 <= first_ifd <= len(data) - 16 and first_ifd % 8 == 0)
    entries = struct.unpack_from(order + "Q", data, first_ifd)[0]
    require(1 <= entries <= 4096 and first_ifd + 8 + entries * 20 + 8 <= len(data))
    require(struct.unpack_from(order + "Q", data, first_ifd + 8 + entries * 20)[0] == 0)
    sizes = {1: 1, 2: 1, 3: 2, 4: 4, 5: 8, 6: 1, 7: 1, 8: 2,
             9: 4, 10: 8, 11: 4, 12: 8, 13: 4, 16: 8, 17: 8, 18: 8}
    dimensions = {}
    previous_tag = -1
    for index in range(entries):
        position = first_ifd + 8 + index * 20
        tag, kind, count, value = struct.unpack_from(order + "HHQQ", data, position)
        require(tag > previous_tag and kind in sizes and count > 0)
        previous_tag = tag
        extent = count * sizes[kind]
        require(extent <= 8 or (value <= len(data) and extent <= len(data) - value))
        if tag in (256, 257):
            require(kind in (3, 4, 16) and count == 1)
            dimensions[tag] = struct.unpack_from(order + {3: "H", 4: "I", 16: "Q"}[kind], data, position + 12)[0]
    require((dimensions.get(256), dimensions.get(257)) == expected_size)
    return {"magic": magic, "offset_bytes": offset_bytes, "reserved": reserved,
            "byte_order": data[:2].decode("ascii"), "first_ifd": first_ifd,
            "entry_bytes": 20, "entries": entries, "width": expected_size[0],
            "height": expected_size[1], "encoded_sha256": sha(data)}


def orient(image, value):
    operations = {2: Image.Transpose.FLIP_LEFT_RIGHT, 3: Image.Transpose.ROTATE_180,
                  4: Image.Transpose.FLIP_TOP_BOTTOM, 5: Image.Transpose.TRANSPOSE,
                  6: Image.Transpose.ROTATE_270, 7: Image.Transpose.TRANSVERSE, 8: Image.Transpose.ROTATE_90}
    return image.transpose(operations[value]) if value != 1 else image.copy()


def jpeg_flat(width, height):
    def marker(t, p):
        return bytes((255, t)) + struct.pack(">H", len(p) + 2) + p
    quant = bytes((0,)) + bytes((8,)) * 64
    table = bytes((0, 1)) + bytes(16) + bytes((16, 1)) + bytes(16)
    frame = bytes((8,)) + struct.pack(">HH", height, width) + bytes((1, 1, 17, 0))
    bits = ((width + 7) // 8) * ((height + 7) // 8) * 2
    entropy = bytes(bits // 8) + (bytes(((1 << (8 - bits % 8)) - 1,)) if bits % 8 else b"")
    return b"\xff\xd8" + marker(0xdb, quant) + marker(0xc0, frame) + marker(0xc4, table) + marker(0xda, bytes((1, 1, 0, 0, 63, 0))) + entropy + b"\xff\xd9"


def exif_preview(primary, preview):
    def entry(tag, type, value):
        return struct.pack("<HHI", tag, type, 1) + (struct.pack("<H", value) + b"\0\0" if type == 3 else struct.pack("<I", value))
    data = b"II\x2a\0" + struct.pack("<I", 8) + struct.pack("<H", 1) + entry(274, 3, 1) + struct.pack("<I", 26)
    data += struct.pack("<H", 4) + entry(259, 3, 6) + entry(274, 3, 1) + entry(513, 4, 80) + entry(514, 4, len(preview)) + bytes(4) + preview
    payload = b"Exif\0\0" + data
    return primary[:2] + b"\xff\xe1" + struct.pack(">H", len(payload) + 2) + payload + primary[2:]


def reduced_tiff():
    # Actual supported 48 MP deflate-gray master plus a reduced 384x288 IFD.
    # Both compressed images are complete; the primary is not a dummy stub.
    primary = zlib.compress(bytes((128,)) * (8000 * 6000), 9)
    preview = zlib.compress(bytes((128,)) * (384 * 288), 9)
    tags = 11
    directory_size = 2 + 12 * tags + 4
    first, second = 8, 8 + directory_size
    data_start = second + directory_size
    def directory(w, h, offset, size, reduced, next):
        values = [(254, 4, reduced), (256, 4, w), (257, 4, h), (258, 3, 8),
                  (259, 3, 8), (262, 3, 1), (273, 4, offset), (274, 3, 1),
                  (277, 3, 1), (278, 4, h), (279, 4, size)]
        out = struct.pack("<H", len(values))
        for tag, type, value in values:
            out += struct.pack("<HHI", tag, type, 1) + (struct.pack("<H", value) + bytes(2) if type == 3 else struct.pack("<I", value))
        return out + struct.pack("<I", next)
    return (b"II\x2a\0" + struct.pack("<I", first)
            + directory(8000, 6000, data_start, len(primary), 0, second)
            + directory(384, 288, data_start + len(primary), len(preview), 1, 0)
            + primary + preview)


ALPHA_COLORS = ((255, 0, 77, 0), (255, 0, 0, 128), (0, 255, 0, 64), (255, 255, 255, 255))


def alpha_pattern(width, height, alpha=True):
    return bytes(v for y in range(height) for x in range(width)
                 for v in (ALPHA_COLORS[(2 if y >= height // 2 else 0) + (1 if x >= width // 2 else 0)]
                           if alpha else ALPHA_COLORS[(2 if y >= height // 2 else 0) + (1 if x >= width // 2 else 0)][:3] + (255,)))


def alpha_tiff(primary_size=(32, 24), preview_size=(16, 12), preview_alpha=2,
               invalid_preview=False, invalid_primary=False):
    """Independent complete deflate strips; no native TIFF encoder/decoder."""
    layers = []
    for index, ((width, height), alpha) in enumerate(((primary_size, 2), (preview_size, preview_alpha))):
        spp = 4 if alpha else 3
        rows = min(1000, height)
        raw_hash = hashlib.sha256()
        encoded = []
        for first_row in range(0, height, rows):
            raw = bytearray()
            for y in range(first_row, min(height, first_row + rows)):
                for side, count in ((0, width // 2), (1, width - width // 2)):
                    color = ALPHA_COLORS[(2 if y >= height // 2 else 0) + side]
                    pixel = bytes(((c * color[3] + 127) // 255 if alpha == 1 and channel < 3 else c)
                                  for channel, c in enumerate(color[:spp]))
                    raw.extend(pixel * count)
            raw_hash.update(raw)
            strip = zlib.compress(raw, 9)
            assert zlib.decompress(strip) == raw, "independent TIFF deflate strip round trip"
            encoded.append(strip)
        layers.append({"width": width, "height": height, "spp": spp, "alpha": alpha,
                       "rows": rows, "strips": encoded, "plain_sha256": raw_hash.hexdigest()})
    counts = [12 if layer["alpha"] else 11 for layer in layers]
    offsets = [8, 8 + 2 + 12 * counts[0] + 4]
    out = bytearray(offsets[1] + 2 + 12 * counts[1] + 4)
    out[:8] = b"II\x2a\0" + struct.pack("<I", 8)
    proofs = []
    for index, layer in enumerate(layers):
        strip_offsets = []
        for strip in layer["strips"]:
            strip_offsets.append(len(out));out.extend(strip)
        alpha_type = 4 if index == 1 and invalid_preview else 3
        alpha_value = 0 if index == 0 and invalid_primary else layer["alpha"]
        tags = [(254, 4, [index]), (256, 4, [layer["width"]]), (257, 4, [layer["height"]]),
                (258, 3, [8] * layer["spp"]), (259, 3, [8]), (262, 3, [2]),
                (273, 4, strip_offsets), (274, 3, [1]), (277, 3, [layer["spp"]]),
                (278, 4, [layer["rows"]]), (279, 4, [len(s) for s in layer["strips"]])]
        if layer["alpha"]:
            tags.append((338, alpha_type, [alpha_value]))
        offset = offsets[index]
        struct.pack_into("<H", out, offset, len(tags))
        for position, (tag, kind, values) in enumerate(tags):
            entry = offset + 2 + position * 12
            struct.pack_into("<HHI", out, entry, tag, kind, len(values))
            payload = struct.pack("<" + ("H" if kind == 3 else "I") * len(values), *values)
            if len(payload) <= 4:
                out[entry + 8:entry + 12] = payload + bytes(4 - len(payload))
            else:
                if len(out) % 2: out.append(0)
                struct.pack_into("<I", out, entry + 8, len(out));out.extend(payload)
        struct.pack_into("<I", out, offset + 2 + len(tags) * 12, offsets[1] if index == 0 else 0)
        proofs.append({"width": layer["width"], "height": layer["height"],
                       "samples_per_pixel": layer["spp"], "extra_samples": alpha_value,
                       "extra_samples_type": alpha_type if layer["alpha"] else None,
                       "raw_bytes": layer["width"] * layer["height"] * layer["spp"],
                       "plain_sha256": layer["plain_sha256"], "strip_count": len(layer["strips"]),
                       "strip_sha256": [sha(s) for s in layer["strips"]]})
    return bytes(out), proofs


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--probe", required=True)
    parser.add_argument("--out", required=True)
    args = parser.parse_args()
    q = Qualification(args.probe, args.out, "base", "authored RGBA + Pillow encoders + exact Fraction area reference")
    q.manifest["pillow_version"] = pillow_version
    image = Image.new("RGBA", (19, 13))
    pixels = [(x * 31 % 256, y * 47 % 256, (x * 13 + y * 29) % 256,
               (0, 64, 128, 255)[(x + y) % 4]) for y in range(13) for x in range(19)]
    image.putdata(pixels)
    q.manifest["authored_rgba_sha256"] = sha(image.tobytes())
    opaque = image.convert("RGB").convert("RGBA")
    bmp = encode(opaque.convert("RGB"), "BMP")
    for edge in (8, 19, 1024):
        q.positive(f"bmp-{edge}", ".bmp", bmp, 19, 13, opaque.tobytes(), edge, "bmp-native")
    png = encode(image, "PNG")
    for edge in (1, 8, 19):
        q.positive(f"png-{edge}", ".png", png, 19, 13, image.tobytes(), edge, "png-default-image")
    for orientation in range(1, 9):
        exif = Image.Exif();exif[274] = orientation
        encoded = encode(image, "PNG", exif=exif)
        expected = orient(image, orientation)
        q.positive(f"png-exif-{orientation}", ".png", encoded, *expected.size, expected.tobytes(), 8, "png-default-image")
    second = Image.new("RGBA", image.size, (20, 220, 70, 255))
    apng = encode(image, "PNG", save_all=True, append_images=[second], duration=100, loop=0)
    q.positive("apng-default", ".apng", apng, 19, 13, image.tobytes(), 8, "apng-default-bounded")
    palette = Image.new("P", (13, 9));palette.putpalette([0, 0, 0, 255, 0, 0, 0, 255, 0, 0, 0, 255] + [0] * (768 - 12))
    palette.putdata([(x + 2 * y) % 4 for y in range(9) for x in range(13)])
    palette.info["transparency"] = 0
    gif_rgba = bytes(v for y in range(9) for x in range(13) for v in
                     ((0, 0, 0, 0), (255, 0, 0, 255), (0, 255, 0, 255), (0, 0, 255, 255))[(x + 2 * y) % 4])
    gif = encode(palette, "GIF", transparency=0, optimize=False)
    q.positive("gif-first", ".gif", gif, 13, 9, gif_rgba, 8, "gif-first-frame")
    gif_animation = encode(palette, "GIF", save_all=True, append_images=[palette.transpose(Image.Transpose.FLIP_LEFT_RIGHT)], transparency=0, optimize=False, duration=100, loop=0)
    q.positive("gif-animation-first", ".gif", gif_animation, 13, 9, gif_rgba, 8, "gif-first-frame")
    webp = encode(image, "WEBP", lossless=True, exact=True)
    q.positive("webp-lossless", ".webp", webp, 19, 13, image.tobytes(), 8, "webp-first-frame")
    animated_webp = encode(image, "WEBP", save_all=True, append_images=[second], lossless=True, exact=True, duration=100, loop=0)
    q.positive("webp-animation-first", ".webp", animated_webp, 19, 13, image.tobytes(), 8, "webp-first-frame")
    for orientation, suffix in ((1, ".tif"), (6, ".tiff")):
        tags = TiffImagePlugin.ImageFileDirectory_v2();tags[274] = orientation
        tiff = encode(image, "TIFF", compression="raw", tiffinfo=tags)
        expected = orient(image, orientation)
        q.positive(f"tiff-orientation-{orientation}", suffix, tiff, *expected.size, expected.tobytes(), 8, "tiff-native")
    big = encode(image, "TIFF", compression="raw", big_tiff=True)
    q.manifest["bigtiff_encoder_proof"] = require_bigtiff(big, image.size)
    for suffix in (".btf", ".tf8", ".bigtiff"):
        q.positive("bigtiff-" + suffix[1:], suffix, big, 19, 13, image.tobytes(), 8, "tiff-native")
    constant = bytes((128, 128, 128, 255)) * (256 * 192)
    primary = jpeg_flat(8000, 6000)
    q.expected("jpeg-48mp-reduced", ".jpg", primary, 256, 256, 192, constant, "jpeg-reduced-idct")
    q.expected("jpeg-48mp-exif", ".jpeg", exif_preview(primary, jpeg_flat(400, 300)), 256, 256, 192, constant, "jpeg-exif-preview")
    q.expected("tiff-48mp-reduced-ifd", ".tiff", reduced_tiff(), 256, 256, 192, constant, "tiff-reduced-ifd")
    alpha_proofs = []
    for case, mode, invalid, selected in (
            ("tiff-alpha-preview-match", 2, False, True),
            ("tiff-alpha-preview-associated", 1, False, True),
            ("tiff-alpha-preview-opaque-fallback", 0, False, False),
            ("tiff-alpha-preview-invalid-fallback", 2, True, False)):
        encoded, proof = alpha_tiff(preview_alpha=mode, invalid_preview=invalid)
        width, height = (16, 12) if selected else (32, 24)
        expected_rgba = alpha_pattern(width, height)
        q.positive(case, ".tiff", encoded, width, height, expected_rgba, 8,
                   "tiff-reduced-ifd" if selected else "tiff-native")
        metadata = q.manifest["rows"][-1]["native_metadata"]
        assert (metadata["decoded_width"], metadata["decoded_height"], metadata["admitted_work_pixels"]) == (width, height, width * height)
        expected = area_rgba(expected_rgba, width, height, 8)[2]
        opaque = area_rgba(alpha_pattern(width, height, False), width, height, 8)[2]
        assert expected != opaque and 0 in expected[3::4] and 128 in expected[3::4]
        alpha_proofs.append({"id": case, "images": proof, "opaque_control_sha256": sha(opaque),
                             "changed_bytes_if_alpha_discarded": sum(a != b for a, b in zip(expected, opaque))})
    large_match, large_proof = alpha_tiff((6000, 4000), (384, 256))
    q.positive("tiff-alpha-preview-large", ".tiff", large_match, 384, 256,
               alpha_pattern(384, 256), 256, "tiff-reduced-ifd")
    metadata = q.manifest["rows"][-1]["native_metadata"]
    assert (metadata["source_width"], metadata["source_height"], metadata["decoded_width"],
            metadata["decoded_height"], metadata["admitted_work_pixels"]) == (6000, 4000, 384, 256, 98304)
    alpha_proofs.append({"id": "tiff-alpha-preview-large", "images": large_proof})
    q.manifest["tiff_alpha_preview_proof"] = alpha_proofs
    q.negative("unknown-signature", ".bin", b"unsupported image")
    # A missing trailer can be recovered. Truncate before the first
    # compressed pixel for the no-raster rejection cases.
    q.negative("png-truncated", ".png", png[:33])
    bad = bytearray(png);bad[29] ^= 1
    q.negative("png-bad-crc", ".png", bad)
    q.negative("jpeg-truncated", ".jpg", primary[:primary.index(b"\xff\xda") + 10])
    bad = bytearray(bmp);bad[18:26] = struct.pack("<II", 65535, 65535)
    q.negative("bmp-dimension-budget", ".bmp", bad)
    q.negative("gif-truncated", ".gif", gif[:13])
    # Streaming area integration now admits 24 MP. Use a genuine 78 MP
    # master beyond the 64 MiPixel work limit to verify rejection when
    # the reduced directory cannot faithfully represent its alpha.
    large_opaque, _ = alpha_tiff((10800, 7200), (384, 256), preview_alpha=0)
    q.negative("tiff-reject-alpha-preview-opaque-budget", ".tiff", large_opaque)
    large_invalid, _ = alpha_tiff((10800, 7200), (384, 256), invalid_preview=True)
    q.negative("tiff-reject-alpha-preview-invalid-budget", ".tiff", large_invalid)
    invalid_primary, _ = alpha_tiff(invalid_primary=True)
    q.negative("tiff-reject-primary-alpha-declaration", ".tiff", invalid_primary, 8)
    q.finish(32, 9)
    print("Thumbnail base qualification: 32 positive / 9 negative PASS", flush=True)


if __name__ == "__main__":
    main()
