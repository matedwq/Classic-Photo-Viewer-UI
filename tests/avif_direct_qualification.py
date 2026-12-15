#!/usr/bin/env python3
"""Independent complete direct-AVIF SDR BGRA qualification.

The decoded planes come from the already mandatory dav1d/libaom gates, never
from the new native container decoder. A Fraction-based colour oracle then
defines the explicit SDR code-value policy. Authored containers retain real
encoded AV1 payloads and exercise item/property/extent admission separately.
"""
from fractions import Fraction as F
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess

from verify_avif_real import boxes, one, obus, primary_id


def require(ok, why):
    if not ok:
        raise RuntimeError("AVIF direct: " + why)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def run(args, *, env=None, timeout=120):
    return subprocess.run([str(x) for x in args], env=env, capture_output=True,
                          timeout=timeout)


class Cursor:
    def __init__(self, data):
        self.data, self.pos = data, 0

    def take(self, count):
        require(count >= 0 and count <= len(self.data) - self.pos, "oracle field bounds")
        value = self.data[self.pos:self.pos + count]
        self.pos += count
        return value

    def number(self, count):
        return int.from_bytes(self.take(count), "big")

    def done(self):
        require(self.pos == len(self.data), "oracle trailing fields")


def container_parts(data):
    """Independent item selection for the bounded qualification corpus."""
    item = primary_id(data)
    mp, me = one(data, 0, len(data), b"meta")
    pp, pe = one(data, mp + 4, me, b"iprp")
    cp, ce = one(data, pp, pe, b"ipco")
    properties = [(k, data[p:e]) for k, p, e in boxes(data, cp, ce)]
    selected = []
    for kind, p, e in boxes(data, pp, pe):
        if kind != b"ipma":
            continue
        c = Cursor(data[p:e])
        version, flags = c.number(1), c.number(3)
        require(version in (0, 1) and flags in (0, 1), "oracle ipma format")
        for _ in range(c.number(4)):
            current, count = c.number(4 if version else 2), c.number(1)
            for _ in range(count):
                index = c.number(2 if flags else 1) & (0x7fff if flags else 0x7f)
                require(index <= len(properties), "oracle property index")
                if current == item and index:
                    selected.append(properties[index - 1])
        c.done()
    configs = [value for kind, value in selected if kind == b"av1C"]
    colors = [value for kind, value in selected if kind == b"colr"]
    require(len(configs) == 1 and len(colors) <= 1, "oracle selected configuration/colour count")
    color = None
    if colors:
        require(len(colors[0]) == 11 and colors[0][:4] == b"nclx" and not colors[0][-1] & 127,
                "oracle baseline colour syntax")
        color = (*struct.unpack(">HHH", colors[0][4:10]), colors[0][10] >> 7)
    lp, le = one(data, mp + 4, me, b"iloc")
    c = Cursor(data[lp:le])
    version, flags = c.number(1), c.number(3)
    require(version in (0, 1, 2) and not flags, "oracle iloc format")
    sizes, second = c.number(1), c.number(1)
    offset_width, size_width = sizes >> 4, sizes & 15
    base_width, index_width = second >> 4, second & 15
    require(all(x in (0, 4, 8) for x in (offset_width, size_width, base_width, index_width)),
            "oracle iloc widths")
    payload = None
    for _ in range(c.number(4 if version == 2 else 2)):
        current = c.number(4 if version == 2 else 2)
        method = c.number(2) if version else 0
        require(method in (0, 1) and c.number(2) == 0, "oracle local construction method")
        base, count = c.number(base_width), c.number(2)
        origin = one(data, mp + 4, me, b"idat")[0] if method else 0
        assembled = bytearray()
        for _ in range(count):
            if version and index_width:
                c.number(index_width)
            offset, size = c.number(offset_width), c.number(size_width)
            begin = origin + base + offset
            require(size > 0 and begin <= len(data) and size <= len(data) - begin,
                    "oracle extent bounds")
            if current == item:
                assembled.extend(data[begin:begin + size])
        if current == item:
            require(payload is None and assembled, "oracle primary extent count")
            payload = bytes(assembled)
    c.done()
    require(payload is not None, "oracle primary not located")
    return configs[0], color, payload


def reference_raster(raw):
    """Read independently produced compact rows, with exact ownership checks."""
    lines = raw.decode("ascii").splitlines()
    require(len(lines) >= 4 and lines[-1] == "DONE", "reference raster framing")
    nr = lines[0].split()
    df = lines[1].split()
    require(nr[0] == "NR" and len(nr) == 10 and df[0] == "DF" and len(df) == 8,
            "reference raster headers")
    pending, profile, primaries, transfer, matrix, full, location, rw, rh = map(int, nr[1:])
    depth, mono, sx, sy, width, height, count = map(int, df[1:])
    require(not pending and depth in (8, 10, 12) and mono in (0, 1) and
            (sx, sy) in ((0, 0), (1, 0), (1, 1)) and width > 0 and height > 0 and
            width * height <= 64 * 1024 * 1024 and count == (1 if mono else 3) and
            (rw, rh) == (width, height) and full in (0, 1) and location in (0, 1, 2),
            "reference raster context")
    planes, cursor = [], 2
    for p in range(count):
        pw = (width + sx) >> sx if p else width
        ph = (height + sy) >> sy if p else height
        plane = []
        for y in range(ph):
            require(cursor < len(lines) - 1, "reference missing row")
            row = lines[cursor].split()
            require(len(row) == pw + 3 and row[:3] == ["DR", str(p), str(y)], "reference row ownership")
            values = list(map(int, row[3:]))
            require(all(0 <= x < 1 << depth for x in values), "reference sample range")
            plane.extend(values)
            cursor += 1
        planes.append(plane)
    require(cursor == len(lines) - 1, "reference excess rows")
    return {"depth": depth, "mono": mono, "sx": sx, "sy": sy,
            "width": width, "height": height, "profile": profile,
            "color": (primaries, transfer, matrix, full), "location": location,
            "planes": planes, "plane_sha256": digest(raw[raw.index(b"DF "):])}


def resolve_color(sequence, nclx):
    if nclx is None:
        return sequence
    require(nclx[3] == sequence[3], "positive range conflict")
    result = []
    for bitstream, container in zip(sequence[:3], nclx[:3]):
        require(bitstream == 2 or container == 2 or bitstream == container,
                "positive specified colour conflict")
        result.append(bitstream if container == 2 else container)
    return (*result, sequence[3])


def color_reference(raster, color):
    """Exact rational code-value oracle; separate from production arithmetic."""
    _, transfer, matrix, full = color
    require(transfer in (1, 2, 4, 5, 6, 7, 13, 14, 15), "positive transfer outside SDR scope")
    coefficients = {1: (F("0.2126"), F("0.0722")), 2: (F("0.299"), F("0.114")),
                    4: (F("0.30"), F("0.11")), 5: (F("0.299"), F("0.114")),
                    6: (F("0.299"), F("0.114")), 7: (F("0.212"), F("0.087")),
                    9: (F("0.2627"), F("0.0593"))}
    depth, mono, sx, sy = (raster[x] for x in ("depth", "mono", "sx", "sy"))
    w, h, loc, planes = (raster[x] for x in ("width", "height", "location", "planes"))
    require(matrix in coefficients or matrix == 0, "positive matrix outside scope")
    require(matrix != 0 or mono or (sx, sy) == (0, 0), "positive subsampled identity")
    step, maximum = 1 << (depth - 8), (1 << depth) - 1
    low, yr, cr = (0, maximum, maximum) if full else (16 * step, 219 * step, 224 * step)

    def quant(value):
        value = min(F(1), max(F(0), value)) * 255
        return (2 * value.numerator + value.denominator) // (2 * value.denominator)

    def axis(position, sub, offset, size):
        coordinate = min(F(size - 1), max(F(0), (F(position) - offset) / 2)) if sub else F(position)
        left = coordinate.numerator // coordinate.denominator
        return left, min(left + 1, size - 1), coordinate - left

    xs, ys = [], []
    if not mono and matrix:
        pw, ph = (w + sx) >> sx, (h + sy) >> sy
        xs = [axis(x, sx, F(0) if loc else F(1, 2), pw) for x in range(w)]
        ys = [axis(y, sy, F(0) if loc == 2 else F(1, 2), ph) for y in range(h)]
        kr, kb = coefficients[matrix]
        kg = 1 - kr - kb

        def chroma(plane, x, y):
            a, b, u = xs[x]
            c, d, v = ys[y]
            top = plane[c * pw + a] * (1 - u) + plane[c * pw + b] * u
            bottom = plane[d * pw + a] * (1 - u) + plane[d * pw + b] * u
            return (top * (1 - v) + bottom * v - (1 << (depth - 1))) / cr

    output = bytearray()
    for y in range(h):
        for x in range(w):
            i = y * w + x
            luma = F(planes[0][i] - low, yr)
            if mono:
                blue = green = red = luma
            elif matrix == 0:
                green = luma
                blue, red = F(planes[1][i] - low, yr), F(planes[2][i] - low, yr)
            else:
                u, v = chroma(planes[1], x, y), chroma(planes[2], x, y)
                blue, red = luma + 2 * (1 - kb) * u, luma + 2 * (1 - kr) * v
                green = (luma - kr * red - kb * blue) / kg
            output.extend((quant(blue), quant(green), quant(red), 255))
    return bytes(output)


def box(kind, payload):
    require(len(kind) == 4 and len(payload) + 8 < 1 << 32, "authored box extent")
    return struct.pack(">I4s", len(payload) + 8, kind) + payload


def nclx_bytes(color):
    return b"nclx" + struct.pack(">HHHB", *color[:3], color[3] << 7)


def authored_container(payload, config, raster, *, color=None, split=False, mdat=False,
                       extras=(), references=(), secondary=b"av01", meta_extra=b"",
                       width=None, pixel_depth=None):
    """Independent BMFF writer, including physically reversed split extents."""
    w = raster["width"] if width is None else width
    depth = raster["depth"] if pixel_depth is None else pixel_depth
    count = 1 if raster["mono"] else 3
    properties = [(b"ispe", b"\0" * 4 + struct.pack(">II", w, raster["height"]), False),
                  (b"av1C", config, True),
                  (b"pixi", b"\0" * 4 + bytes([count]) + bytes([depth]) * count, False)]
    if color is not None:
        properties.append((b"colr", nclx_bytes(color), False))
    properties.extend(extras)
    require(len(properties) < 128, "authored property budget")
    ftyp = box(b"ftyp", b"avif" + b"\0" * 4 + b"mif1")
    if split:
        mid = max(1, len(payload) // 2)
        require(mid < len(payload), "authored split extent size")
        first, last = payload[:mid], payload[mid:]
        physical = last + b"unused extent gap" + first
        extents = [(len(last) + len(b"unused extent gap"), len(first)), (0, len(last))]
    else:
        physical, extents = payload, [(0, len(payload))]
    secondary_offset = len(physical)
    if references:
        physical += b"\0" * 4 + b"Exif metadata fixture\0"
    origin = len(ftyp) + 8 if mdat else 0
    infe = lambda item, kind: box(b"infe", b"\x02\0\0\0" + struct.pack(">HH", item, 0) +
                                 kind + b"\0" + (b"application/rdf+xml\0" if kind == b"mime" else b""))
    iinf = b"\0" * 4 + struct.pack(">H", 2 if references else 1) + infe(1, b"av01")
    if references:
        iinf += infe(2, secondary)
    iloc = b"\x01\0\0\0\x44\0" + struct.pack(">H", 2 if references else 1)
    iloc += struct.pack(">HHHH", 1, 0 if mdat else 1, 0, len(extents))
    iloc += b"".join(struct.pack(">II", origin + off, size) for off, size in extents)
    if references:
        iloc += struct.pack(">HHHHII", 2, 0 if mdat else 1, 0, 1,
                            origin + secondary_offset, len(physical) - secondary_offset)
    ipco = box(b"ipco", b"".join(box(kind, value) for kind, value, _ in properties))
    associations = bytes(i + 1 | (128 if essential else 0)
                         for i, (_, _, essential) in enumerate(properties))
    ipma = box(b"ipma", b"\0" * 4 + struct.pack(">IHB", 1, 1, len(associations)) + associations)
    meta = b"\0" * 4 + box(b"pitm", b"\0" * 4 + b"\0\x01") + box(b"iinf", iinf)
    meta += box(b"iloc", iloc) + box(b"iprp", ipco + ipma)
    if references:
        meta += box(b"iref", b"\0" * 4 + b"".join(
            box(kind, struct.pack(">HHH", source, 1, target)) for kind, source, target in references))
    if not mdat:
        meta += box(b"idat", physical)
    return ftyp + (box(b"mdat", physical) if mdat else b"") + box(b"meta", meta + meta_extra)


def config_for_real_obu(payload, raster):
    """Read the short operating-point prefix independently of native probes."""
    sequences = [payload[p:p + n] for kind, _, p, n in obus(payload) if kind == 1]
    require(len(sequences) == 1, "authored sequence count")
    bits = "".join(f"{b:08b}" for b in sequences[0])
    position = 0

    def read(count):
        nonlocal position
        require(count <= len(bits) - position, "authored sequence prefix bounds")
        value = int(bits[position:position + count], 2)
        position += count
        return value

    profile, still, reduced = read(3), read(1), read(1)
    tier = 0
    if reduced:
        require(still == 1, "authored reduced still flag")
        level = read(5)
    else:
        require(read(1) == 0, "authored timing scope")
        read(1)  # initial_display_delay_present_flag; no decoder model when timing is absent
        require(read(5) == 0 and read(12) == 0, "authored single operating point")
        level = read(5)
        tier = read(1) if level > 7 else 0
    require(profile == raster["profile"], "authored independent profile")
    depth, mono = raster["depth"], raster["mono"]
    sx, sy = (1, 1) if mono else (raster["sx"], raster["sy"])
    return bytes([0x81, profile << 5 | level,
                  tier << 7 | int(depth > 8) << 6 | int(depth == 12) << 5 |
                  mono << 4 | sx << 3 | sy << 2 | raster["location"], 0])


def traced_color_header(payload, raster, root, ff, ff_env):
    """Use the external coded-bitstream reader, not native NR annotations."""
    stem = root / ("direct-header-" + digest(payload))
    ivf = stem.with_suffix(".ivf")
    ivf.write_bytes(struct.pack("<4sHH4sHHIIII", b"DKIF", 0, 32, b"AV01",
                                raster["width"], raster["height"], 1, 1, 1, 0) +
                    struct.pack("<IQ", len(payload), 0) + payload)
    process = run([ff, "-hide_banner", "-i", ivf, "-c:v", "copy",
                   "-bsf:v", "trace_headers", "-f", "null", "-"], env=ff_env)
    trace = process.stderr.decode(errors="replace")
    stem.with_suffix(".txt").write_bytes(process.stderr)
    require(process.returncode == 0, "independent colour header trace: " + trace[-1500:])
    fields, active = {}, False
    for line in trace.splitlines():
        if "Sequence Header" in line:
            active = True
        elif any(marker in line for marker in ("Frame Header", "Temporal Delimiter", "Tile Group",
                                               "Metadata OBU", "Padding OBU")):
            active = False
        if active:
            match = re.search(r"\]\s+\d+\s+(\w+(?:\[\d+\])?)\s+[01]+\s*=\s*(\d+)\s*$", line)
            if match:
                fields.setdefault(match[1], set()).add(int(match[2]))

    def value(name, default=None):
        values = fields.get(name, {default} if default is not None else set())
        require(len(values) == 1, "independent colour header missing/ambiguous " + name)
        return next(iter(values))

    description = value("color_description_present_flag")
    require(description in (0, 1), "independent colour description flag")
    cp, tc, mc = (tuple(value(name) for name in ("color_primaries", "transfer_characteristics", "matrix_coefficients"))
                  if description else (2, 2, 2))
    full = value("color_range", 1 if (cp, tc, mc) == (1, 13, 0) else None)
    position = value("chroma_sample_position", 0)
    return {"method": "trace-headers", "obu_sha256": digest(payload), "description": description,
            "color": [cp, tc, mc, full], "chroma_position": position,
            "profile": value("seq_profile"), "trace_file": stem.with_suffix(".txt").name,
            "trace_sha256": digest(process.stderr)}


def qualify(build, root, fixtures, manifest, report, save, ff, ff_env):
    build, root, fixtures = Path(build), Path(root), Path(fixtures)
    probe = build / "avif_direct_probe"
    result = {"status": "MISMATCH", "original_files": 0, "grain_files": 0,
              "authored_files": 0, "positive": 0, "negative": 0, "pixels": 0,
              "coverage": [], "rows": [], "negative_rows": [], "header_proofs": []}
    report["avif_direct"] = result
    expected_cache, sources, covered = {}, {}, set()
    wanted = {"depth-8", "depth-10", "depth-12", "mono", "layout-00", "layout-10", "layout-11",
              "original-containers", "active-grain", "superres-grain", "grain-color-after-synthesis",
              "idat", "split-idat", "mdat", "split-mdat", "no-colr", "nclx-fill", "nclx-unspecified",
              "specified-cicp", "square-pasp", "config-sequence", "padding", "temporal-delimiter",
              "metadata-exif", "metadata-mime", "unknown-nonessential", "malformed", "unsupported",
              "range-conflict", "cicp-conflict", "hdr", "icc", "transforms", "dependencies"}
    baseline = manifest["real_native_rasters"]
    grains = manifest["real_grain_frames"]
    require(baseline["status"] == grains["status"] == "PASS" and baseline["files"] == 58 and
            grains["files"] == grains["dual_oracle_files"] == 13, "prerequisite complete rasters")
    prior_restored = {row["file"]: row for row in manifest["real_restored_frames"]["rows"]}
    grain_by_hash = {row["sha256"]: row for row in grains["rows"]}
    require(len(grain_by_hash) == grains["files"], "unique real grain payloads")
    baseline_headers = {row["obu_sha256"]: row for row in manifest["positive"]}
    header_proofs = {}
    require(len(baseline_headers) == 31, "independent baseline sequence headers")

    def check_header(payload, raster):
        sha = digest(payload)
        if sha not in header_proofs:
            if sha in baseline_headers:
                row = baseline_headers[sha]
                seq = row["sequence_expected"]
                proof = {"method": "baseline-trace", "obu_sha256": sha,
                         "source": row["file"], "source_sha256": row["sha256"],
                         "description": seq["color_description"],
                         "color": [seq[x] for x in ("primaries", "transfer", "matrix", "full_range")],
                         "chroma_position": seq["chroma_position"], "profile": seq["profile"]}
            else:
                proof = traced_color_header(payload, raster, root, ff, ff_env)
                (fixtures / proof["trace_file"]).write_bytes((root / proof["trace_file"]).read_bytes())
            header_proofs[sha] = proof
            result["header_proofs"].append(proof)
        proof = header_proofs[sha]
        require(tuple(proof["color"]) == raster["color"] and proof["chroma_position"] == raster["location"] and
                proof["profile"] == raster["profile"], "native raster metadata differs from independent sequence header")
        return proof

    def positive(name, data, raster, color, origin, features=(), source=None):
        require(re.fullmatch(r"[a-z0-9-]+\.avif", name) is not None, "fixture filename")
        path = fixtures / name
        if origin != "original":
            path.write_bytes(data)
        require(path.read_bytes() == data, "positive source identity")
        config, declared, payload = container_parts(data)
        selected = resolve_color(raster["color"], declared)
        require(selected == color, "independent selected colour")
        key = (raster["plane_sha256"], color[2], color[3], raster["location"])
        if key not in expected_cache:
            expected_cache[key] = color_reference(raster, color)
        expected = expected_cache[key]
        output = root / (Path(name).stem + ".direct-native.bgra")
        output.unlink(missing_ok=True)
        process = run([probe, path, output])
        (root / (Path(name).stem + ".direct-error.txt")).write_bytes(process.stderr)
        require(process.returncode == 0, name + " native exit " + str(process.returncode) + ": " +
                process.stderr.decode(errors="replace")[-2000:])
        metadata = json.loads(process.stdout)
        want = {"width": raster["width"], "height": raster["height"], "bytes": len(expected)}
        require(metadata == want and output.is_file(), name + " output metadata/extent")
        actual = output.read_bytes()
        if actual != expected:
            (root / (Path(name).stem + ".direct-reference.bgra")).write_bytes(expected)
            mismatch = next((i for i, (a, b) in enumerate(zip(actual, expected)) if a != b),
                            min(len(actual), len(expected)))
            raise RuntimeError("AVIF direct pixel mismatch " + name + " byte " + str(mismatch) +
                               " native " + str(actual[mismatch:mismatch + 1]) +
                               " reference " + str(expected[mismatch:mismatch + 1]))
        require(path.read_bytes() == data, name + " modified source")
        output.unlink()
        features = set(features) | {"depth-" + str(raster["depth"]),
                                   "mono" if raster["mono"] else "layout-" + str(raster["sx"]) + str(raster["sy"])}
        covered.update(features)
        row = {"file": name, "sha256": digest(data), "obu_sha256": digest(payload),
               "config_sha256": digest(config), "status": "EXACT", "origin": origin,
               "width": raster["width"], "height": raster["height"], "bytes": len(expected),
               "reference_sha256": digest(expected), "native_sha256": digest(actual),
               "plane_sha256": raster["plane_sha256"], "color": list(color),
               "coverage": sorted(features)}
        if source is not None:
            row["source"] = source
        result["rows"].append(row)
        result["positive"] += 1
        result["pixels"] += len(expected) // 4
        result[origin + "_files"] += 1
        result["coverage"] = sorted(covered)
        save()
        print("AVIF direct", name, "EXACT", raster["width"], raster["height"], flush=True)
        return row

    def negative(label, data, code, features):
        name = "direct-reject-" + label + ".avif"
        path, output = fixtures / name, root / ("direct-reject-" + label + ".bgra")
        path.write_bytes(data)
        output.unlink(missing_ok=True)
        process = run([probe, path, output])
        require(process.returncode == code and not output.exists() and path.read_bytes() == data,
                label + " classified rejection/no-output/immutable input: exit " + str(process.returncode) +
                " " + process.stderr.decode(errors="replace")[-1000:])
        features = set(features) | {"malformed" if code == 2 else "unsupported"}
        covered.update(features)
        result["negative_rows"].append({"file": name, "sha256": digest(data), "exit": code,
                                        "coverage": sorted(features),
                                        "error": process.stderr.decode(errors="replace")[-1000:]})
        result["negative"] += 1
        result["coverage"] = sorted(covered)
        save()

    for row in baseline["rows"]:
        data = (fixtures / row["file"]).read_bytes()
        require(row["status"] == "EXACT" and digest(data) == row["sha256"], "original AVIF source proof")
        config, color, payload = container_parts(data)
        require(digest(payload) == row["obu_sha256"], "original independent extent assembly")
        if row["grain_pending"]:
            grain = grain_by_hash[row["obu_sha256"]]
            raw = (root / Path(grain["file"]).stem).with_suffix(".grain1.reference.txt").read_bytes()
            require(grain["status"] == "EXACT" and grain["dual_oracle"] and
                    digest(raw) == grain["evidence"]["--native-raster"], "original grain dual oracle proof")
        else:
            raw = (root / Path(row["file"]).stem).with_suffix(".native-raster-reference.txt").read_bytes()
            require(row["dual_oracle"] and digest(raw) == row["reference_sha256"] == row["native_sha256"] and
                    row["libaom_sha256"] == prior_restored[row["file"]]["reference_sha256"],
                    "original dual oracle proof")
        raster = reference_raster(raw)
        check_header(payload, raster)
        source = {"file": row["file"], "sha256": row["sha256"], "obu_sha256": row["obu_sha256"],
                  "raster_sha256": digest(raw), "dual_oracle": True}
        sources[row["file"]] = (config, payload, raster, source)
        positive(row["file"], data, raster, resolve_color(raster["color"], color), "original",
                 {"original-containers"} | ({"active-grain"} if row["grain_pending"] else set()), source)

    # Small, independently decoded source for container and colour variants.
    selected = min((value for value in sources.values()
                    if value[2]["depth"] == 8 and not value[2]["mono"] and
                    (value[2]["sx"], value[2]["sy"]) == (1, 1) and value[2]["color"][:3] == (2, 2, 2)),
                   key=lambda value: value[2]["width"] * value[2]["height"])
    config, payload, raster, source = selected
    default = raster["color"]

    def authored(label, *, features=(), r=raster, p=payload, c=config, proof=source, color=default, **kwargs):
        data = authored_container(p, c, r, color=color, **kwargs)
        return positive("direct-" + label + ".avif", data, r, resolve_color(r["color"], color),
                        "authored", features, proof)

    for split, mdat in ((False, False), (True, False), (False, True), (True, True)):
        label = ("split-" if split else "") + ("mdat" if mdat else "idat")
        authored(label, split=split, mdat=mdat, features={label})
    authored("no-colr", color=None, features={"no-colr"})
    for matrix in (1, 4, 5, 6, 7, 9):
        authored("matrix-" + str(matrix), color=(1, 13, matrix, default[3]), features={"nclx-fill"})
    authored("square-pasp", extras=[(b"pasp", struct.pack(">II", 3, 3), False)], features={"square-pasp"})
    authored("unknown-property", extras=[(b"zzzz", b"opaque unneeded property", False)],
             features={"unknown-nonessential"})
    sequence_obus = [payload[start:p + n] for kind, start, p, n in obus(payload) if kind == 1]
    require(len(sequence_obus) == 1, "baseline config sequence")
    authored("config-sequence", c=config[:4] + sequence_obus[0], features={"config-sequence"})
    authored("padding", p=payload + b"\x7a\x03\0\0\0", c=config[:4] + b"\x7a\x02\0\0",
             features={"padding"})
    authored("temporal-delimiter", p=b"\x12\0" + payload, features={"temporal-delimiter"})
    for kind, label in ((b"Exif", "exif"), (b"mime", "mime")):
        authored("metadata-" + label, references=[(b"cdsc", 2, 1)], secondary=kind,
                 features={"metadata-" + label})

    # Encode no new image: an independent test-only BSF changes only CICP.
    # The complete displayed samples must still match the old dual reference.
    colored_obu = fixtures / "direct-cicp.obu"
    changed = run([ff, "-v", "error", "-y", "-i", fixtures / source["file"], "-map", "0:v:0",
                   "-c:v", "copy", "-bsf:v",
                   "av1_metadata=color_primaries=1:transfer_characteristics=13:matrix_coefficients=1",
                   "-f", "obu", colored_obu], env=ff_env)
    require(changed.returncode == 0, "independent CICP BSF: " + changed.stderr.decode(errors="replace")[-1500:])
    colored_payload = colored_obu.read_bytes()
    non_sequence = lambda value: b"".join(value[start:p + n] for kind, start, p, n in obus(value)
                                         if kind not in (1, 2))
    require(non_sequence(payload) == non_sequence(colored_payload), "BSF changed encoded frame bytes")
    trace = run([ff, "-hide_banner", "-f", "obu", "-i", colored_obu, "-c:v", "copy",
                 "-bsf:v", "trace_headers", "-f", "null", "-"], env=ff_env)
    require(trace.returncode == 0, "CICP independent header trace")
    trace_text = trace.stderr.decode(errors="replace")
    for field, value in (("color_primaries", 1), ("transfer_characteristics", 13), ("matrix_coefficients", 1)):
        actual = {int(v) for v in re.findall(r"\b" + field + r"\s+[01]+\s*=\s*(\d+)", trace_text)}
        require(actual == {value}, "CICP independent trace field " + field)
    decoded = run([ff, "-v", "error", "-xerror", "-err_detect", "explode", "-c:v", "libaom-av1",
                   "-f", "obu", "-i", colored_obu, "-frames:v", "1", "-pix_fmt", "yuv420p",
                   "-f", "rawvideo", "-"], env=ff_env)
    plane_bytes = bytes(value for plane in raster["planes"] for value in plane)
    require(decoded.returncode == 0 and decoded.stdout == plane_bytes, "CICP BSF independent decoded sample identity")
    (root / "direct-cicp-trace.txt").write_text(trace_text)
    colored_raster = dict(raster, color=(1, 13, 1, default[3]))
    check_header(colored_payload, colored_raster)
    colored_config = config_for_real_obu(colored_payload, colored_raster)
    colored_proof = dict(source, rewritten_obu="direct-cicp.obu", rewritten_sha256=digest(colored_payload))
    result["cicp_rewrite"] = {"file": "direct-cicp.obu", "sha256": digest(colored_payload),
                              "source": source["file"], "source_sha256": source["sha256"],
                              "source_obu_sha256": digest(payload),
                              "frame_sha256": digest(non_sequence(payload)),
                              "reference_samples_sha256": digest(plane_bytes),
                              "decoded_samples_sha256": digest(decoded.stdout),
                              "color": list(colored_raster["color"]), "status": "PASS"}
    for label, color in (("specified-matching", colored_raster["color"]),
                         ("specified-unspecified", (2, 2, 2, default[3])),
                         ("specified-primary-unspecified", (2, 13, 1, default[3])),
                         ("specified-transfer-unspecified", (1, 2, 1, default[3])),
                         ("specified-matrix-unspecified", (1, 13, 2, default[3])),
                         ("specified-no-colr", None)):
        authored(label, r=colored_raster, p=colored_payload, c=colored_config, proof=colored_proof,
                 color=color, features={"specified-cicp", "nclx-unspecified" if color and 2 in color[:3] else "no-colr" if color is None else "nclx-fill"})

    # Real grain/superres containers use untouched externally qualified OBUs.
    grain_identity_case = False
    for index, row in enumerate(grains["rows"]):
        raw = (root / Path(row["file"]).stem).with_suffix(".grain1.reference.txt").read_bytes()
        content = (fixtures / row["file"]).read_bytes()
        require(row["status"] == "EXACT" and row["dual_oracle"] and digest(content) == row["sha256"] and
                digest(raw) == row["evidence"]["--native-raster"], "grain source and independent raster proof")
        gr = reference_raster(raw)
        check_header(content, gr)
        gc = config_for_real_obu(content, gr)
        gp = {"file": row["file"], "sha256": row["sha256"], "obu_sha256": row["sha256"],
              "raster_sha256": digest(raw), "dual_oracle": True}
        features = {"active-grain"} | ({"superres-grain"} if "superres" in row["coverage"] else set())
        positive("direct-grain-" + f"{index:02d}" + ".avif",
                 authored_container(content, gc, gr, color=gr["color"], split=True),
                 gr, gr["color"], "grain", features, gp)
        ceiling = 235 << (gr["depth"] - 8)
        if (not grain_identity_case and not gr["mono"] and (gr["sx"], gr["sy"]) == (0, 0) and
                gr["color"][2] == 2 and row["grain"]["clip"] == 1 and
                (row["grain"]["chroma_from_luma"] or row["grain"]["cb_values"]) and
                (row["grain"]["chroma_from_luma"] or row["grain"]["cr_values"]) and
                any(value > ceiling for plane in gr["planes"][1:] for value in plane)):
            # Limited-range identity BGRA saturates both 235 and 240 to 255,
            # hiding a premature identity-grain clipping error. Change only
            # the range declaration and independently prove unchanged planes;
            # full-range output exposes that otherwise invisible error.
            range_input = root / "direct-grain-range-input.ivf"
            range_input.write_bytes(struct.pack("<4sHH4sHHIIII", b"DKIF", 0, 32, b"AV01",
                                                 gr["width"], gr["height"], 1, 1, 1, 0) +
                                     struct.pack("<IQ", len(content), 0) + content)
            range_obu = fixtures / "direct-grain-range.obu"
            changed = run([ff, "-v", "error", "-y", "-i", range_input, "-map", "0:v:0",
                           "-c:v", "copy", "-bsf:v", "av1_metadata=color_range=1", "-f", "obu", range_obu], env=ff_env)
            require(changed.returncode == 0, "grain range BSF: " + changed.stderr.decode(errors="replace")[-1500:])
            range_payload = range_obu.read_bytes()
            require(non_sequence(content) == non_sequence(range_payload), "range BSF changed grain frame bytes")
            range_raster = dict(gr, color=(*gr["color"][:3], 1))
            check_header(range_payload, range_raster)
            fmt = "yuv444p" + (str(gr["depth"]) + "le" if gr["depth"] > 8 else "")
            plane_bytes = b"".join(value.to_bytes(2 if gr["depth"] > 8 else 1, "little")
                                   for plane in gr["planes"] for value in plane)
            decoder_hashes = {}
            for decoder in ("libdav1d", "libaom-av1"):
                decoded = run([ff, "-v", "error", "-xerror", "-err_detect", "explode", "-c:v", decoder,
                               "-f", "obu", "-i", range_obu, "-frames:v", "1", "-pix_fmt", fmt,
                               "-f", "rawvideo", "-"], env=ff_env)
                require(decoded.returncode == 0 and decoded.stdout == plane_bytes,
                        "grain range BSF independent displayed sample identity: " + decoder)
                decoder_hashes[decoder] = digest(decoded.stdout)
            display_color = (*gr["color"][:2], 0, 1)
            correct = color_reference(range_raster, display_color)
            control = dict(range_raster, planes=[gr["planes"][0]] +
                           [[min(value, ceiling) for value in plane] for plane in gr["planes"][1:]])
            premature = color_reference(control, display_color)
            changed_bytes = sum(a != b for a, b in zip(correct, premature))
            require(changed_bytes > 0, "grain colour ordering counterfactual is invisible")
            range_config = config_for_real_obu(range_payload, range_raster)
            range_proof = dict(gp, rewritten_obu="direct-grain-range.obu", rewritten_sha256=digest(range_payload))
            result["grain_color_order"] = {
                "status": "PASS", "file": "direct-grain-range.obu", "sha256": digest(range_payload),
                "source": row["file"], "source_sha256": row["sha256"],
                "frame_sha256": digest(non_sequence(content)), "depth": gr["depth"], "clip": 1,
                "sequence_color": list(range_raster["color"]), "display_color": list(display_color),
                "reference_samples_sha256": digest(plane_bytes), "decoders": decoder_hashes,
                "reference_bgra_sha256": digest(correct), "premature_bgra_sha256": digest(premature),
                "counterfactual_changed_bytes": changed_bytes}
            authored("grain-identity", r=range_raster, p=range_payload, c=range_config, proof=range_proof,
                     color=display_color, features={"grain-color-after-synthesis"})
            grain_identity_case = True
    require(grain_identity_case, "grain identity ordering control unavailable")

    def reject(label, code=3, features=(), r=raster, p=payload, c=config, color=default, **kwargs):
        negative(label, authored_container(p, c, r, color=color, **kwargs), code, features)

    reject("range-conflict", color=(*default[:3], 1 - default[3]), features={"range-conflict"})
    for index, label, value in ((0, "primaries", 9), (1, "transfer", 1), (2, "matrix", 6)):
        color = list(colored_raster["color"])
        color[index] = value
        reject("specified-" + label, r=colored_raster, p=colored_payload, c=colored_config,
               color=tuple(color), features={"cicp-conflict"})
    for label, color in (("pq", (2, 16, 2, default[3])), ("hlg", (2, 18, 2, default[3])),
                         ("matrix-unhandled", (2, 2, 8, default[3])),
                         ("matrix-rgb-subsampled", (2, 2, 0, default[3])),
                         ("wide-primaries", (257, 2, 2, default[3])),
                         ("wide-transfer", (2, 257, 2, default[3])),
                         ("wide-matrix", (2, 2, 257, default[3]))):
        reject(label, color=color, features={"hdr"} if label in ("pq", "hlg") else set())
    for kind in (b"prof", b"rICC", b"zzzz"):
        reject("color-" + kind.decode().lower(), extras=[(b"colr", kind + b"unimplemented profile", False)],
               features={"icc"})
    for kind in (b"clli", b"mdcv", b"cclv", b"amve", b"reve", b"ndwt"):
        reject("property-" + kind.decode(), extras=[(kind, b"\0" * 32, False)], features={"hdr"})
    for kind, data in ((b"irot", b"\0"), (b"imir", b"\0"),
                       (b"clap", struct.pack(">IIIIiIiI", raster["width"], 1, raster["height"], 1, 0, 1, 0, 1))):
        reject("transform-" + kind.decode(), extras=[(kind, data, False)], features={"transforms"})
    reject("nonsquare-pasp", extras=[(b"pasp", struct.pack(">II", 2, 1), False)], features={"transforms"})
    for kind in (b"auxl", b"prem", b"dimg", b"thmb", b"zzzz"):
        for source_id, target_id in ((1, 2), (2, 1)):
            reject("reference-" + kind.decode() + "-" + str(source_id),
                   references=[(kind, source_id, target_id)], features={"dependencies"})
    reject("cdsc-image-source", references=[(b"cdsc", 2, 1)], features={"dependencies"})
    reject("cdsc-outgoing", references=[(b"cdsc", 1, 2)], secondary=b"Exif", features={"dependencies"})
    reject("aux-property", extras=[(b"auxC", b"\0" * 4 + b"urn:mpeg:mpegB:cicp:systems:auxiliary:alpha\0", False)],
           features={"dependencies"})
    reject("grouping", meta_extra=box(b"grpl", b"\0" * 4), features={"dependencies"})
    reject("essential-unknown", extras=[(b"zzzz", b"unimplemented", True)], features={"dependencies"})
    reject("item-metadata", p=payload + b"\x2a\x02\x01\x80", features={"hdr"})
    reject("config-metadata", c=config[:4] + b"\x2a\x02\x01\x80", features={"hdr"})
    reject("item-unknown-obu", p=payload + b"\x5a\x01\0")
    reject("config-frame", c=config[:4] + b"\x32\x01\0")
    reject("config-delay", c=config[:3] + b"\x10")
    reject("ispe-mismatch", code=2, width=raster["width"] + 1)
    reject("pixi-mismatch", code=2, pixel_depth=10)
    reject("config-mismatch", code=2, c=bytes([config[0], config[1] ^ 1, *config[2:4]]))
    reject("duplicate-nclx", code=2, extras=[(b"colr", nclx_bytes(default), False)])
    reject("reserved-nclx", code=2, color=None,
           extras=[(b"colr", nclx_bytes(default)[:-1] + bytes([(default[3] << 7) | 1]), False)])
    reject("invalid-marker", code=2, c=b"\x01" + config[1:])
    negative("truncated", authored_container(payload, config, raster, color=default)[:-1], 2, set())
    require(result["original_files"] == baseline["files"] == 58 and result["grain_files"] == grains["files"] == 13 and
            result["authored_files"] == 25 and result["positive"] == len(result["rows"]) == 96 and
            result["negative"] == len(result["negative_rows"]) == 51 and wanted <= covered,
            "mandatory complete container coverage missing " + str(sorted(wanted - covered)))
    require(len({x["file"] for x in result["rows"] + result["negative_rows"]}) == result["positive"] + result["negative"],
            "duplicate complete container fixtures")
    result["required_coverage"] = sorted(wanted)
    expected_headers = ({row["obu_sha256"] for row in baseline["rows"]} |
                        {row["sha256"] for row in grains["rows"]} |
                        {result["cicp_rewrite"]["sha256"], result["grain_color_order"]["sha256"]})
    result["independent_headers"] = len(header_proofs)
    result["baseline_headers"] = sum(proof["method"] == "baseline-trace" for proof in header_proofs.values())
    result["traced_headers"] = sum(proof["method"] == "trace-headers" for proof in header_proofs.values())
    require(set(header_proofs) == expected_headers and len(expected_headers) == 72 and
            result["baseline_headers"] == 31 and result["traced_headers"] == 41,
            "complete independent CICP/range/chroma header coverage")
    result["status"] = "PASS"
    save()
    print("Strict direct AVIF BGRA qualification PASS", json.dumps(
        {k: v for k, v in result.items() if k not in ("rows", "negative_rows", "header_proofs", "cicp_rewrite", "grain_color_order")}, sort_keys=True), flush=True)
    return result
