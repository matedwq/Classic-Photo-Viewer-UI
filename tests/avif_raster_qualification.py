#!/usr/bin/env python3
"""Independent AVIF transforms, native-plane grids and straight-alpha gates.

Only previously dual-decoder-qualified real AV1 payloads provide pixels.
The BMFF writer, matrix operations, planar mosaic and rational alpha model
are independent of the production graph/transform implementation.
"""
import copy
from fractions import Fraction as F
import json
from pathlib import Path
import struct

from avif_direct_qualification import (box, color_reference, container_parts,
    digest, nclx_bytes, obus, reference_raster, require, resolve_color, run,
    traced_color_header)

ALPHA = b"urn:mpeg:mpegB:cicp:systems:auxiliary:alpha"
INHERIT = object()


def clamp_quant(value):
    value = min(F(1), max(F(0), value)) * 255
    return (2 * value.numerator + value.denominator) // (2 * value.denominator)


def clap(width, height, crop_width, crop_height, x=0, y=0, scale=1):
    ox, oy = F(x) - F(width - crop_width, 2), F(y) - F(height - crop_height, 2)
    values = (crop_width * scale, scale, crop_height * scale, scale,
              ox.numerator * scale, ox.denominator * scale,
              oy.numerator * scale, oy.denominator * scale)
    return (b"clap", struct.pack(">IIIIiIiI", *values), True)


def rotation(turns):
    return b"irot", bytes([turns]), True


def mirror(axis):
    return b"imir", bytes([axis]), True


def transform_reference(image, transforms):
    """Operate on a matrix of pixels; no native coordinate formula reused."""
    width, height, bgra = image
    matrix = [[bgra[4 * (y * width + x):4 * (y * width + x + 1)]
               for x in range(width)] for y in range(height)]
    for kind, raw, _ in transforms:
        if kind == b"clap":
            wn, wd, hn, hd, xn, xd, yn, yd = struct.unpack(">IIIIiIiI", raw)
            w, h = F(wn, wd), F(hn, hd)
            x, y = F(len(matrix[0]) - w, 2) + F(xn, xd), F(len(matrix) - h, 2) + F(yn, yd)
            require(all(v.denominator == 1 for v in (w, h, x, y)), "raster oracle fractional crop")
            w, h, x, y = map(int, (w, h, x, y))
            require(w > 0 and h > 0 and x >= 0 and y >= 0 and
                    x + w <= len(matrix[0]) and y + h <= len(matrix), "raster oracle crop bounds")
            matrix = [row[x:x + w] for row in matrix[y:y + h]]
        elif kind == b"irot":
            require(len(raw) == 1 and raw[0] <= 3, "raster oracle rotation")
            for _ in range(raw[0]):
                matrix = list(map(list, zip(*matrix)))[::-1]
        elif kind == b"imir":
            require(raw in (b"\0", b"\x01"), "raster oracle mirror")
            matrix = [row[::-1] for row in matrix] if raw[0] else matrix[::-1]
        elif kind == b"pasp":
            x, y = struct.unpack(">II", raw)
            require(x == y and x > 0, "raster oracle aspect ratio")
    return len(matrix[0]), len(matrix), b"".join(pixel for row in matrix for pixel in row)


def planar_grid(tiles, rows, columns, width, height):
    """Select each destination sample from its independently decoded tile."""
    first = tiles[0]
    tw, th = first["width"], first["height"]
    require(len(tiles) == rows * columns and tw * (columns - 1) < width <= tw * columns and
            th * (rows - 1) < height <= th * rows, "raster oracle grid coverage")
    for tile in tiles:
        require(all(tile[k] == first[k] for k in ("width", "height", "depth", "mono", "sx", "sy", "location")),
                "raster oracle mixed grid format")
    planes = []
    for p in range(1 if first["mono"] else 3):
        sx, sy = (first["sx"], first["sy"]) if p else (0, 0)
        scale_x, scale_y = 1 << sx, 1 << sy
        require(tw % scale_x == 0 and th % scale_y == 0, "raster oracle unaligned grid")
        pw, ph = (width + scale_x - 1) // scale_x, (height + scale_y - 1) // scale_y
        tile_width, tile_height = tw // scale_x, th // scale_y
        plane = []
        for y in range(ph):
            row, local_y = divmod(y, tile_height)
            for x in range(pw):
                column, local_x = divmod(x, tile_width)
                plane.append(tiles[row * columns + column]["planes"][p][local_y * tile_width + local_x])
        planes.append(plane)
    return dict(first, width=width, height=height, planes=planes)


def apply_alpha(image, opacity):
    width, height, pixels = image
    require(opacity["mono"] and (opacity["width"], opacity["height"]) == (width, height), "raster oracle alpha geometry")
    maximum = (1 << opacity["depth"]) - 1
    result = bytearray(pixels)
    for i, value in enumerate(opacity["planes"][0]):
        result[4 * i + 3] = clamp_quant(F(value, maximum))
    return width, height, bytes(result)


def item_properties(raster, config=None, color=None, transforms=(), extras=()):
    count = 1 if raster["mono"] else 3
    out = [(b"ispe", b"\0" * 4 + struct.pack(">II", raster["width"], raster["height"]), False)]
    if config is not None:
        out.append((b"av1C", config, True))
    out.append((b"pixi", b"\0" * 4 + bytes([count]) + bytes([raster["depth"]]) * count, False))
    if color is not None:
        out.append((b"colr", nclx_bytes(color), False))
    out.extend(transforms)
    out.extend(extras)
    return out


def direct_item(source, item_id, *, color=INHERIT, transforms=(), extras=(), alpha=False, hidden=None):
    if color is INHERIT:
        color = source["nclx"]
    if alpha:
        extras = [*extras, (b"auxC", b"\0" * 4 + ALPHA + b"\0", True)]
    return {"id": item_id, "type": b"av01", "data": source["payload"],
            "hidden": item_id != 1 if hidden is None else hidden,
            "properties": item_properties(source["raster"], source["config"], color, transforms, extras)}


def grid_item(item_id, rows, columns, width, height, tile_raster, *, color=None,
              transforms=(), alpha=False, wide=False, extras=()):
    raster = dict(tile_raster, width=width, height=height)
    payload = bytes([0, int(wide), rows - 1, columns - 1]) + struct.pack(">II" if wide else ">HH", width, height)
    if alpha:
        extras = [*extras, (b"auxC", b"\0" * 4 + ALPHA + b"\0", True)]
    return {"id": item_id, "type": b"grid", "data": payload, "hidden": item_id != 1,
            "properties": item_properties(raster, None, color, transforms, extras)}


def file_bytes(items, references=(), *, primary=1, split=False, storage="idat"):
    """Write a local item graph; split extents have reversed physical order."""
    items = sorted(items, key=lambda item: item["id"])
    require(len({item["id"] for item in items}) == len(items), "authored duplicate item id")
    ftyp = box(b"ftyp", b"avif" + b"\0" * 4 + b"mif1")
    physical, extents = bytearray(), {}
    for item in items:
        if item.get("located", True) is False:
            continue
        start, data = len(physical), item["data"]
        if split and len(data) > 1:
            middle = len(data) // 2
            first, last = data[:middle], data[middle:]
            physical.extend(last + b"unreferenced gap" + first)
            extents[item["id"]] = [(start + len(last) + len(b"unreferenced gap"), len(first)), (start, len(last))]
        else:
            physical.extend(data)
            extents[item["id"]] = [(start, len(data))]
    origin = len(ftyp) + 8 if storage == "mdat" else 0
    iinf = b"\0" * 4 + struct.pack(">H", len(items))
    iloc = b"\x01\0\0\0\x44\0" + struct.pack(">H", len(extents))
    properties, associations = [], []
    for item in items:
        kind, item_id = item["type"], item["id"]
        infe = bytes([2, 0, 0, int(item.get("hidden", False))]) + struct.pack(">HH", item_id, 0) + kind + b"\0"
        if kind == b"mime":
            infe += b"application/rdf+xml\0"
        iinf += box(b"infe", infe)
        if item_id in extents:
            current = extents[item_id]
            iloc += struct.pack(">HHHH", item_id, int(storage == "idat"), 0, len(current))
            iloc += b"".join(struct.pack(">II", origin + offset, 0x7fffffff if item.get("bad_extent") else size)
                             for offset, size in current)
        selected = []
        for kind, value, essential in item.get("properties", []):
            properties.append(box(kind, value))
            selected.append((len(properties), essential))
        associations.append((item_id, selected))
    wide = len(properties) >= 128
    ipma = bytes([0, 0, 0, int(wide)]) + struct.pack(">I", len(associations))
    for item_id, selected in associations:
        ipma += struct.pack(">HB", item_id, len(selected))
        ipma += b"".join((index | ((0x8000 if wide else 0x80) if essential else 0)).to_bytes(2 if wide else 1, "big")
                         for index, essential in selected)
    meta = b"\0" * 4 + box(b"pitm", b"\0" * 4 + struct.pack(">H", primary))
    meta += box(b"iinf", iinf) + box(b"iloc", iloc)
    meta += box(b"iprp", box(b"ipco", b"".join(properties)) + box(b"ipma", ipma))
    if references:
        meta += box(b"iref", b"\0" * 4 + b"".join(
            box(kind, struct.pack(">HH", source, len(targets)) + b"".join(struct.pack(">H", target) for target in targets))
            for kind, source, targets in references))
    if storage == "idat":
        meta += box(b"idat", bytes(physical))
    return ftyp + (box(b"mdat", bytes(physical)) if storage == "mdat" else b"") + box(b"meta", meta)


def qualify(build, root, fixtures, manifest, report, save, ff, ff_env):
    build, root, fixtures = Path(build), Path(root), Path(fixtures)
    require(manifest["avif_direct"]["status"] == "PASS", "raster requires qualified direct API")
    probe = build / "avif_raster_probe"
    result = {"status": "MISMATCH", "positive": 0, "negative": 0, "pixels": 0,
              "alpha_zero": 0, "alpha_partial": 0, "alpha_opaque": 0, "straight_alpha_sensitive_bytes": 0,
              "coverage": [], "rows": [], "negative_rows": [], "mutations": []}
    report["avif_raster"] = result
    originals = {row["file"]: row for row in manifest["real_native_rasters"]["rows"]}
    headers = {row["obu_sha256"]: row for row in manifest["avif_direct"]["header_proofs"]}
    restored = {row["file"]: row for row in manifest["real_restored_frames"]["rows"]}
    cache, rgb_cache, covered = {}, {}, set()
    gui = {}
    required = {"depth-8", "depth-10", "depth-12", "mono", "layout-00", "layout-10", "layout-11",
                "direct", "rotate-0", "rotate-1", "rotate-2", "rotate-3", "mirror-0", "mirror-1",
                "clap", "rational-clap", "single-pixel", "transform-order", "square-pasp", "grid",
                "grid-cropped", "grid-repeated", "grid-order", "grid-global-chroma", "grid-wide-fields",
                "grid-odd-444", "grid-odd-mono", "grid-color", "idat", "mdat", "split-extents",
                "unselected-graph", "alpha-direct", "alpha-grid", "alpha-8", "alpha-10", "alpha-12",
                "alpha-colr-ignored", "alpha-before-transforms", "independent-alpha-grid", "straight-alpha",
                "malformed", "unsupported", "graph-rejection", "geometry-rejection", "budget-rejection"}

    def source(name):
        if name not in cache:
            row = originals[name]
            require(row["status"] == "EXACT" and row["dual_oracle"] and not row["grain_pending"], "raster source dual oracle")
            data = (fixtures / name).read_bytes()
            config, nclx, payload = container_parts(data)
            raw = (root / Path(name).stem).with_suffix(".native-raster-reference.txt").read_bytes()
            require(digest(data) == row["sha256"] and digest(payload) == row["obu_sha256"] and
                    digest(raw) == row["reference_sha256"] == row["native_sha256"] and
                    row["libaom_sha256"] == restored[name]["reference_sha256"], "raster source identity")
            raster = reference_raster(raw)
            header = headers[row["obu_sha256"]]
            require(tuple(header["color"]) == raster["color"] and header["chroma_position"] == raster["location"] and
                    header["profile"] == raster["profile"], "raster source independent header")
            cache[name] = {"name": name, "config": config, "nclx": nclx, "payload": payload, "raster": raster,
                           "proof": {"file": name, "sha256": row["sha256"], "obu_sha256": row["obu_sha256"],
                                     "raster_sha256": digest(raw), "plane_sha256": raster["plane_sha256"]}}
        return cache[name]

    def pick(depth, layout, width=63, height=47):
        mono, sx, sy = layout
        choices = [row["file"] for row in manifest["positive"]
                   if row["sequence_expected"]["depth"] == depth and row["sequence_expected"]["mono"] == mono and
                   (mono or (row["sequence_expected"]["sx"], row["sequence_expected"]["sy"]) == (sx, sy)) and
                   (row["expected"]["width"], row["expected"]["height"]) == (width, height)]
        require(len(choices) >= 1, "raster fixture selection")
        return source(sorted(choices)[0])

    def rgb(src, color=INHERIT):
        raster = src["raster"]
        color = resolve_color(raster["color"], src["nclx"]) if color is INHERIT else color
        key = (src["name"], color)
        if key not in rgb_cache:
            rgb_cache[key] = (raster["width"], raster["height"], color_reference(raster, color))
        return rgb_cache[key]

    def positive(label, items, references, expected, sources, features, *, storage="idat", split=True, gui_name=None):
        name = "raster-" + label + ".avif"
        data = file_bytes(items, references, storage=storage, split=split)
        path, output = fixtures / name, root / ("raster-" + label + ".bgra")
        path.write_bytes(data)
        output.unlink(missing_ok=True)
        process = run([probe, path, output])
        (root / ("raster-" + label + ".error.txt")).write_bytes(process.stderr)
        require(process.returncode == 0, name + " decode exit " + str(process.returncode) + ": " + process.stderr.decode(errors="replace")[-2000:])
        width, height, pixels = expected
        require(json.loads(process.stdout) == {"width": width, "height": height, "bytes": len(pixels)} and
                output.is_file(), name + " raster metadata")
        actual = output.read_bytes()
        if actual != pixels:
            (root / ("raster-" + label + ".reference.bgra")).write_bytes(pixels)
            offset = next((i for i, (a, b) in enumerate(zip(actual, pixels)) if a != b), min(len(actual), len(pixels)))
            raise RuntimeError("AVIF graph raster mismatch " + name + " byte " + str(offset) +
                               " native=" + str(actual[offset:offset + 1]) + " reference=" + str(pixels[offset:offset + 1]))
        require(path.read_bytes() == data, name + " input changed")
        output.unlink()
        features = set(features) | {storage} | ({"split-extents"} if split else set())
        for src in sources:
            raster = src["raster"]
            features.update({"depth-" + str(raster["depth"]), "mono" if raster["mono"] else
                             "layout-" + str(raster["sx"]) + str(raster["sy"])})
        alpha = pixels[3::4]
        zeros, opaque = alpha.count(0), alpha.count(255)
        partial = len(alpha) - zeros - opaque
        sensitivity = sum(a < 255 and pixels[4 * i + c] != (pixels[4 * i + c] * a + 127) // 255
                          for i, a in enumerate(alpha) for c in range(3)) if partial or zeros else 0
        if sensitivity:
            features.add("straight-alpha")
        covered.update(features)
        row = {"file": name, "sha256": digest(data), "status": "EXACT", "width": width, "height": height,
               "bytes": len(pixels), "reference_sha256": digest(pixels), "native_sha256": digest(actual),
               "sources": [src["proof"] for src in {src["name"]: src for src in sources}.values()],
               "alpha_zero": zeros, "alpha_partial": partial, "alpha_opaque": opaque,
               "straight_alpha_sensitive_bytes": sensitivity, "coverage": sorted(features)}
        result["rows"].append(row)
        result["positive"] += 1
        result["pixels"] += width * height
        for field in ("alpha_zero", "alpha_partial", "alpha_opaque", "straight_alpha_sensitive_bytes"):
            result[field] += row[field]
        result["coverage"] = sorted(covered)
        if gui_name:
            require(zeros > 0 and partial > 0 and width <= 2048 and height <= 2048, "GUI meaningful alpha raster")
            gui[gui_name] = (data, expected, name)
        save()
        print("AVIF graph", name, "EXACT", width, height, flush=True)
        return row

    def negative(label, items, references=(), code=2, features=(), *, raw=None):
        data = file_bytes(items, references) if raw is None else raw
        name = "raster-reject-" + label + ".avif"
        path, output = fixtures / name, root / ("raster-reject-" + label + ".bgra")
        path.write_bytes(data)
        output.unlink(missing_ok=True)
        process = run([probe, path, output])
        require(process.returncode == code and not output.exists() and path.read_bytes() == data,
                name + " classification/no-output/source: exit " + str(process.returncode) + " " + process.stderr.decode(errors="replace")[-1000:])
        features = set(features) | {"malformed" if code == 2 else "unsupported"}
        covered.update(features)
        result["negative_rows"].append({"file": name, "sha256": digest(data), "exit": code,
                                        "coverage": sorted(features), "error": process.stderr.decode(errors="replace")[-1000:]})
        result["negative"] += 1
        result["coverage"] = sorted(covered)
        save()

    layouts = {"mono": (1, 0, 0), "420": (0, 1, 1), "422": (0, 1, 0), "444": (0, 0, 0)}
    for depth in (8, 10, 12):
        for label, layout in layouts.items():
            src = pick(depth, layout)
            positive("direct-" + str(depth) + "-" + label, [direct_item(src, 1)], [], rgb(src), [src], {"direct"})
            w, h = src["raster"]["width"], src["raster"]["height"]
            transforms = [clap(w, h, w - 3, h - 5, scale=3), rotation(1), mirror(1)]
            positive("crop-" + str(depth) + "-" + label, [direct_item(src, 1, transforms=transforms)], [],
                     transform_reference(rgb(src), transforms), [src], {"clap", "rational-clap", "transform-order"})
    small = pick(8, layouts["420"])
    for turns in range(4):
        for axis in (None, 0, 1):
            transforms = [rotation(turns)] + ([mirror(axis)] if axis is not None else [])
            features = {"rotate-" + str(turns)} | ({"mirror-" + str(axis)} if axis is not None else set())
            positive("orientation-" + str(turns) + "-" + ("none" if axis is None else str(axis)),
                     [direct_item(small, 1, transforms=transforms)], [], transform_reference(rgb(small), transforms), [small], features)
    w, h = small["raster"]["width"], small["raster"]["height"]
    for label, transforms in (("rational-full-crop", [clap(w, h, w, h, scale=5)]),
                              ("even-crop", [clap(w, h, w - 4, h - 4)]),
                              ("square-pasp", [(b"pasp", struct.pack(">II", 7, 7), False)])):
        positive(label, [direct_item(small, 1, transforms=transforms)], [], transform_reference(rgb(small), transforms), [small],
                 {"square-pasp"} if label == "square-pasp" else {"clap", "rational-clap"})
    tiny = pick(12, layouts["mono"])
    transforms = [clap(tiny["raster"]["width"], tiny["raster"]["height"], 1, 1), rotation(3)]
    positive("single-pixel", [direct_item(tiny, 1, transforms=transforms)], [], transform_reference(rgb(tiny), transforms), [tiny], {"single-pixel"})

    def grid_case(srcs, rows=2, columns=2, width=None, height=None, *, color=None, tile_color=INHERIT,
                  transforms=(), wide=False, master=1, first_tile=10, alpha=False):
        base = srcs[0]["raster"]
        width = base["width"] * columns if width is None else width
        height = base["height"] * rows if height is None else height
        unique = {src["name"]: (first_tile + i, src) for i, src in enumerate({s["name"]: s for s in srcs}.values())}
        ids = [unique[src["name"]][0] for src in srcs]
        items = [grid_item(master, rows, columns, width, height, base, color=color, transforms=transforms, wide=wide, alpha=alpha)]
        items.extend(direct_item(src, item_id, color=tile_color) for item_id, src in unique.values())
        mosaic = planar_grid([src["raster"] for src in srcs], rows, columns, width, height)
        effective = resolve_color(mosaic["color"], srcs[0]["nclx"] if tile_color is INHERIT else tile_color)
        effective = resolve_color(effective, color)
        expected = (width, height, color_reference(mosaic, effective)) if not alpha else None
        return items, [(b"dimg", master, ids)], mosaic, expected

    for depth in (8, 10, 12):
        for label, layout in layouts.items():
            src = pick(depth, layout, 96, 64)
            crop_x, crop_y = (4, 6) if label == "420" else (4, 5) if label == "422" else (3, 5)
            items, refs, _, expected = grid_case([src] * 4, width=192 - crop_x, height=128 - crop_y)
            positive("grid-" + str(depth) + "-" + label, items, refs, expected, [src],
                     {"grid", "grid-cropped", "grid-repeated"}, storage="mdat" if depth == 8 and label == "420" else "idat")
    a, b = source("intrabc-color-repeat.avif"), source("intrabc-color-edited.avif")
    require(rgb(a)[2] != rgb(b)[2], "grid tile order control must change RGB")
    order = [a, b, b, a]
    items, refs, _, expected = grid_case(order, width=1020, height=506)
    aw, ah, ap = rgb(a)
    bp = rgb(b)[2]
    naive = bytearray()
    for y in range(expected[1]):
        for x in range(expected[0]):
            tile = order[(y // ah) * 2 + x // aw]
            pixel = ap if tile["name"] == a["name"] else bp
            index = 4 * ((y % ah) * aw + x % aw)
            naive.extend(pixel[index:index + 4])
    seam_changes = sum(x != y for x, y in zip(expected[2], naive))
    require(seam_changes > 0, "global chroma grid counterfactual must change BGRA")
    result["global_chroma_control"] = {"changed_bytes": seam_changes, "reference_sha256": digest(expected[2]),
                                        "per_tile_bgra_sha256": digest(naive)}
    positive("grid-order-seams", items, refs, expected, order, {"grid", "grid-order", "grid-global-chroma"})
    for label, src in (("odd-444", source("sgr-target-005.avif")),
                       ("odd-mono", source("gray-still1-tiles1x2.avif"))):
        items, refs, _, expected = grid_case([src] * 4, width=src["raster"]["width"] * 2 - 3,
                                           height=src["raster"]["height"] * 2 - 5)
        positive("grid-" + label, items, refs, expected, [src], {"grid", "grid-" + label})
    normal = pick(8, layouts["420"], 96, 64)
    gray = pick(8, layouts["mono"], 96, 64)
    items, refs, _, expected = grid_case([gray] * 4, wide=True)
    positive("grid-wide", items, refs, expected, [gray], {"grid", "grid-wide-fields"})
    color = (1, 13, 1, normal["raster"]["color"][3])
    for label, gc, tc in (("master", color, INHERIT), ("tiles", None, color)):
        items, refs, _, expected = grid_case([normal] * 4, color=gc, tile_color=tc)
        positive("grid-color-" + label, items, refs, expected, [normal], {"grid", "grid-color"})
    items, refs, _, expected = grid_case([gray] * 4)
    items += [direct_item(normal, 50), direct_item(normal, 51),
              {"id": 60, "type": b"Exif", "data": b"\0\0\0\0II*\0\x08\0\0\0\0\0\0\0\0\0", "properties": []}]
    refs += [(b"zzzz", 50, [51]), (b"cdsc", 60, [1])]
    positive("unselected-graph", items, refs, expected, [gray, normal], {"grid", "unselected-graph"})

    for depth in (8, 10, 12):
        opacity = pick(depth, layouts["mono"])
        require(opacity["raster"]["color"][3] == 1, "alpha full-range source")
        for label, layout in layouts.items():
            master = pick(depth, layout)
            extras, alpha_color = [], INHERIT
            features = {"alpha-direct", "alpha-" + str(depth)}
            if label == "444":
                features.add("alpha-colr-ignored")
                if depth == 8:
                    alpha_color = (9, 16, 9, 0)
                else:
                    alpha_color = None
                    extras = [(b"colr", (b"prof" if depth == 10 else b"zzzz") + b"opaque unused auxiliary colour payload", False)]
            items = [direct_item(master, 1), direct_item(opacity, 2, color=alpha_color, extras=extras, alpha=True)]
            expected = apply_alpha(rgb(master), opacity["raster"])
            positive("alpha-direct-" + str(depth) + "-" + label, items, [(b"auxl", 2, [1])], expected,
                     [master, opacity], features, gui_name="03.AVIF" if depth == 10 and label == "420" else None)
        master, opacity = pick(depth, layouts["420"], 96, 64), pick(depth, layouts["mono"], 96, 64)
        transforms = [rotation(1)] if depth == 8 else [clap(188, 122, 184, 118), rotation(3), mirror(0)]
        items, refs, _, color_image = grid_case([master] * 4, width=188, height=122, transforms=transforms)
        alpha_items, alpha_refs, alpha_raster, _ = grid_case([opacity] * 4, width=188, height=122,
                                                            master=2, first_tile=30, alpha=True)
        expected = transform_reference(apply_alpha(color_image, alpha_raster), transforms)
        positive("alpha-grids-" + str(depth), items + alpha_items, refs + alpha_refs + [(b"auxl", 2, [1])],
                 expected, [master, opacity], {"alpha-grid", "alpha-" + str(depth), "alpha-before-transforms"},
                 gui_name="01.avif" if depth == 8 else None)
        alpha_items, alpha_refs, alpha_raster, _ = grid_case([opacity], rows=1, columns=1, master=2, first_tile=30, alpha=True)
        positive("alpha-grid-direct-master-" + str(depth), [direct_item(master, 1)] + alpha_items,
                 alpha_refs + [(b"auxl", 2, [1])], apply_alpha(rgb(master), alpha_raster), [master, opacity],
                 {"alpha-grid", "alpha-" + str(depth)})
        items, refs, _, color_image = grid_case([master], rows=1, columns=1)
        positive("alpha-direct-grid-master-" + str(depth), items + [direct_item(opacity, 2, alpha=True)],
                 refs + [(b"auxl", 2, [1])], apply_alpha(color_image, opacity["raster"]), [master, opacity],
                 {"alpha-direct", "alpha-" + str(depth)})
    opacity = source("intra-skip-gray.avif")
    require(opacity["raster"]["color"][3] == 1, "independent alpha grid full-range source")
    items, refs, _, color_image = grid_case([normal] * 3, rows=1, columns=3)
    alpha_items, alpha_refs, alpha_raster, _ = grid_case([opacity] * 5, rows=1, columns=5,
                                                        width=288, height=64, master=2, first_tile=30, alpha=True)
    positive("alpha-independent-grid", items + alpha_items, refs + alpha_refs + [(b"auxl", 2, [1])],
             apply_alpha(color_image, alpha_raster), [normal, opacity], {"alpha-grid", "independent-alpha-grid"})

    # Negative cases use the same genuine encoded items, changing one graph,
    # declaration or geometry at a time. Explicit scope stays separate from
    # malformed data; no failed call may create output or alter its source.
    def direct_reject(label, transforms, code):
        negative(label, [direct_item(small, 1, transforms=transforms)], code=code, features={"geometry-rejection"})
    direct_reject("fractional-clap-extent", [(b"clap", struct.pack(">IIIIiIiI", 2 * w - 1, 2, h, 1, 0, 1, 0, 1), True)], 3)
    direct_reject("fractional-clap-origin", [(b"clap", struct.pack(">IIIIiIiI", w - 2, 1, h - 2, 1, -1, 2, -1, 2), True)], 3)
    direct_reject("nonzero-clap-origin", [clap(w, h, w - 2, h - 2, x=1, y=1)], 3)
    direct_reject("clap-outside", [clap(w, h, w - 2, h - 2, x=-1)], 2)
    direct_reject("zero-clap-extent", [(b"clap", struct.pack(">IIIIiIiI", 0, 1, h, 1, 0, 1, 0, 1), True)], 2)
    direct_reject("zero-clap-denominator", [(b"clap", struct.pack(">IIIIiIiI", w, 0, h, 1, 0, 1, 0, 1), True)], 2)
    direct_reject("reserved-irot", [rotation(4)], 2)
    direct_reject("reserved-imir", [mirror(2)], 2)
    direct_reject("duplicate-irot", [rotation(1), rotation(2)], 2)
    direct_reject("reverse-clap-order", [rotation(1), clap(h, w, h - 2, w - 2)], 3)
    direct_reject("reverse-mirror-order", [mirror(0), rotation(1)], 3)
    direct_reject("nonsquare-pasp", [(b"pasp", struct.pack(">II", 2, 1), False)], 3)
    base_items, base_refs, _, _ = grid_case([normal] * 4)

    def grid_reject(label, mutate, code=2, features=()):
        items, refs = copy.deepcopy(base_items), copy.deepcopy(base_refs)
        mutate(items, refs)
        negative(label, items, refs, code, {"graph-rejection", *features})

    grid_reject("missing-dimg", lambda items, refs: refs.clear())
    grid_reject("duplicate-dimg", lambda items, refs: refs.append(copy.deepcopy(refs[0])))
    grid_reject("few-grid-tiles", lambda items, refs: refs[0][2].pop())
    grid_reject("extra-grid-tile", lambda items, refs: refs[0][2].append(10))
    grid_reject("missing-tile", lambda items, refs: refs[0][2].__setitem__(0, 999))
    grid_reject("unlocated-tile", lambda items, refs: items[1].__setitem__("located", False))
    grid_reject("grid-self-cycle", lambda items, refs: refs[0][2].__setitem__(0, 1))
    grid_reject("nested-grid", lambda items, refs: items.__setitem__(1, grid_item(10, 1, 1, 96, 64, normal["raster"])), 3)
    grid_reject("grid-ispe-mismatch", lambda items, refs: items[0]["properties"].__setitem__(0, (b"ispe", b"\0" * 4 + struct.pack(">II", 193, 128), False)), features={"geometry-rejection"})
    grid_reject("grid-truncated-payload", lambda items, refs: items[0].__setitem__("data", items[0]["data"][:-1]))
    grid_reject("grid-reserved-flags", lambda items, refs: items[0].__setitem__("data", b"\0\x02" + items[0]["data"][2:]))
    grid_reject("grid-uncovered-output", lambda items, refs: items.__setitem__(0, grid_item(1, 2, 2, 194, 128, normal["raster"])), features={"geometry-rejection"})
    grid_reject("grid-empty-edge-tile", lambda items, refs: items.__setitem__(0, grid_item(1, 2, 2, 96, 128, normal["raster"])), features={"geometry-rejection"})
    grid_reject("grid-odd-output-width", lambda items, refs: items.__setitem__(0, grid_item(1, 2, 2, 191, 128, normal["raster"])), 3, {"geometry-rejection"})
    grid_reject("grid-odd-output-height", lambda items, refs: items.__setitem__(0, grid_item(1, 2, 2, 192, 127, normal["raster"])), 3, {"geometry-rejection"})
    grid_reject("tile-local-transform", lambda items, refs: items[1]["properties"].append(rotation(1)), 3)
    grid_reject("tile-essential-property", lambda items, refs: items[1]["properties"].append((b"zzzz", b"unknown", True)), 3)
    grid_reject("unknown-grid-reference", lambda items, refs: refs.append((b"zzzz", 1, [10])), 3)
    grid_reject("unknown-tile-reference", lambda items, refs: refs.append((b"zzzz", 10, [1])), 3)
    grid_reject("tile-bad-extent", lambda items, refs: items[1].__setitem__("bad_extent", True))
    grid_reject("grid-has-av1c", lambda items, refs: items[0]["properties"].append((b"av1C", normal["config"], True)))
    grid_reject("tile-pixi-mismatch", lambda items, refs: items[1]["properties"].__setitem__(2, (b"pixi", b"\0" * 4 + b"\x03\x0a\x0a\x0a", False)))
    for label, other, code in (("geometry", pick(8, layouts["420"]), 2),
                               ("depth", pick(10, layouts["420"], 96, 64), 3),
                               ("layout", pick(8, layouts["444"], 96, 64), 3)):
        def mutate(items, refs, other=other):
            items.append(direct_item(other, 11))
            refs[0][2][1] = 11
        grid_reject("mixed-grid-" + label, mutate, code, {"geometry-rejection"})
    def conflicting_color(items, refs):
        items[0]["properties"].append((b"colr", nclx_bytes((1, 13, 1, 0)), False))
        items[1]["properties"][-1] = (b"colr", nclx_bytes((1, 13, 6, 0)), False)
    grid_reject("conflicting-grid-color", conflicting_color, 3)
    tiny_mono = pick(8, layouts["mono"])
    items, refs, _, _ = grid_case([tiny_mono] * 4)
    negative("small-grid-tile", items, refs, 3, {"geometry-rejection"})
    for label, src in (("420", pick(8, layouts["420"], 321, 257)),
                       ("422", pick(12, layouts["422"], 385, 193))):
        items = [grid_item(1, 2, 2, src["raster"]["width"] * 2, src["raster"]["height"] * 2, src["raster"]), direct_item(src, 10)]
        negative("odd-grid-tile-" + label, items, [(b"dimg", 1, [10] * 4)], 3, {"geometry-rejection"})
    large = pick(10, layouts["444"], 513, 385)
    items = [grid_item(1, 16, 16, 513 * 16, 385 * 16, large["raster"]), direct_item(large, 10)]
    negative("grid-work-budget", items, [(b"dimg", 1, [10] * 256)], 3, {"budget-rejection"})
    items = [grid_item(1, 65, 64, 96 * 64, 64 * 65, normal["raster"]), direct_item(normal, 10)]
    negative("grid-tile-budget", items, [(b"dimg", 1, [10] * (65 * 64))], 3, {"budget-rejection"})

    alpha_source = pick(8, layouts["mono"], 96, 64)
    alpha_base = [direct_item(normal, 1), direct_item(alpha_source, 2, alpha=True)]
    alpha_refs = [(b"auxl", 2, [1])]

    def alpha_reject(label, mutate, code=2):
        items, refs = copy.deepcopy(alpha_base), copy.deepcopy(alpha_refs)
        mutate(items, refs)
        negative(label, items, refs, code, {"graph-rejection"})

    alpha_reject("alpha-missing-auxc", lambda items, refs: items[1]["properties"].pop())
    alpha_reject("alpha-unknown-type", lambda items, refs: items[1]["properties"].__setitem__(-1, (b"auxC", b"\0" * 4 + b"unknown auxiliary\0", True)), 3)
    alpha_reject("alpha-subtype", lambda items, refs: items[1]["properties"].__setitem__(-1, (b"auxC", b"\0" * 4 + ALPHA + b"\0extra", True)), 3)
    alpha_reject("alpha-duplicate-reference", lambda items, refs: refs.append(copy.deepcopy(refs[0])))
    def second_alpha(items, refs):
        items.append(direct_item(alpha_source, 3, alpha=True))
        refs.append((b"auxl", 3, [1]))
    alpha_reject("alpha-multiple", second_alpha)
    alpha_reject("alpha-outgoing-master", lambda items, refs: refs.__setitem__(0, (b"auxl", 1, [2])))
    alpha_reject("alpha-cycle", lambda items, refs: refs.append((b"auxl", 1, [2])))
    alpha_reject("alpha-color-plane", lambda items, refs: items.__setitem__(1, direct_item(normal, 2, alpha=True)))
    alpha_reject("alpha-depth", lambda items, refs: items.__setitem__(1, direct_item(pick(10, layouts["mono"], 96, 64), 2, alpha=True)))
    alpha_reject("alpha-geometry", lambda items, refs: items.__setitem__(1, direct_item(pick(8, layouts["mono"]), 2, alpha=True)))
    alpha_reject("alpha-local-transform", lambda items, refs: items[1]["properties"].append(rotation(0)), 3)
    alpha_reject("alpha-premultiplied", lambda items, refs: refs.append((b"prem", 1, [2])), 3)
    alpha_reject("alpha-unknown-reference", lambda items, refs: refs.append((b"zzzz", 2, [1])), 3)
    alpha_reject("alpha-malformed-colr", lambda items, refs: items[1]["properties"].__setitem__(3, (b"colr", b"nclx" + struct.pack(">HHHB", 2, 2, 2, 129), False)))
    ai, ar, _, _ = grid_case([alpha_source], rows=1, columns=1, master=2, first_tile=30, alpha=True)
    ai[1]["properties"].append(rotation(0))
    negative("alpha-grid-tile-transform", [direct_item(normal, 1)] + ai, ar + [(b"auxl", 2, [1])], 3, {"graph-rejection"})

    # A real-header mutation exercises the mandatory alpha range declaration.
    altered = fixtures / "raster-alpha-limited.obu"
    process = run([ff, "-v", "error", "-y", "-i", fixtures / alpha_source["name"], "-c:v", "copy",
                   "-bsf:v", "av1_metadata=color_range=0", "-f", "obu", altered], env=ff_env)
    require(process.returncode == 0, "alpha limited-range mutation")
    payload = altered.read_bytes()
    frames = lambda value: b"".join(value[start:p + n] for kind, start, p, n in obus(value) if kind not in (1, 2))
    require(frames(payload) == frames(alpha_source["payload"]), "alpha range mutation changed frame")
    header = traced_color_header(payload, alpha_source["raster"], root, ff, ff_env)
    require(header["color"][3] == 0, "independent alpha limited range trace")
    (fixtures / header["trace_file"]).write_bytes((root / header["trace_file"]).read_bytes())
    result["mutations"].append({"file": altered.name, "sha256": digest(payload), "source": alpha_source["name"],
                                "source_sha256": alpha_source["proof"]["sha256"], "kind": "alpha-limited-range",
                                "source_obu_sha256": alpha_source["proof"]["obu_sha256"],
                                "frame_sha256": digest(frames(payload)),
                                "header": header})
    bad_alpha = direct_item(alpha_source, 2, alpha=True)
    bad_alpha["data"] = payload
    negative("alpha-limited-range", [direct_item(normal, 1), bad_alpha], [(b"auxl", 2, [1])], 2, {"graph-rejection"})

    # The strict API continues to reject every negative above. The viewer
    # has explicit display rules for four of these inputs. Build independent
    # pixel expectations from the externally decoded planes for dispatch.
    def display_reference(label, image):
        row = next(r for r in result["negative_rows"] if r["file"] == "raster-reject-" + label + ".avif")
        width, height, pixels = image
        require(len(pixels) == width * height * 4, "display reference size")
        row.update(width=width, height=height, bytes=len(pixels), reference_sha256=digest(pixels))

    for label, origin in (("fractional-clap-origin", 0), ("nonzero-clap-origin", 1)):
        crop = clap(w, h, w - 2, h - 2, x=origin, y=origin)
        display_reference(label, transform_reference(rgb(small), [crop]))
    # The rendered grid's explicit BT.709 property takes precedence over
    # individual tile properties. Convert the mosaic after joining the planes.
    mosaic = planar_grid([normal["raster"]] * 4, 2, 2, 192, 128)
    display_reference("conflicting-grid-color", (192, 128, color_reference(mosaic, (1, 13, 1, 0))))
    # Only the range bit changed, so the independent luma remains valid.
    opacity = alpha_source["raster"]
    require(opacity["depth"] == 8, "limited-range alpha bit depth")
    samples = [clamp_quant(F(v - 16, 219)) for v in opacity["planes"][0]]
    display_reference("alpha-limited-range", apply_alpha(rgb(normal), dict(opacity, planes=[samples])))
    save()

    require(set(gui) == {"01.avif", "03.AVIF"}, "GUI selected raster cases")
    gui_dir = fixtures / "avif-gui"
    gui_dir.mkdir(exist_ok=True)
    gui_report = {"revision": manifest["revision"], "files": [], "cases": []}
    for name in ("01.avif", "03.AVIF"):
        data, (width, height, pixels), case = gui[name]
        reference_name = Path(name).stem + ".bgra"
        reference = struct.pack("<II", width, height) + pixels
        for filename, content, kind in ((name, data, "image"), (reference_name, reference, "reference")):
            (gui_dir / filename).write_bytes(content)
            gui_report["files"].append({"name": filename, "sha256": digest(content), "kind": kind})
        gui_report["cases"].append({"name": name, "source_case": case, "width": width, "height": height,
                                    "reference": reference_name, "pixels_sha256": digest(pixels)})
    (gui_dir / "manifest.json").write_text(json.dumps(gui_report, indent=2) + "\n")
    result["gui"] = gui_report
    require(result["positive"] == len(result["rows"]) == 81 and result["negative"] == len(result["negative_rows"]) == 59,
            "raster exact case counts: " + str((result["positive"], result["negative"])))
    require(required <= covered and result["alpha_zero"] > 0 and result["alpha_partial"] > 0 and
            result["alpha_opaque"] > 0 and result["straight_alpha_sensitive_bytes"] > 0,
            "raster coverage missing " + str(sorted(required - covered)))
    require(len({row["file"] for row in result["rows"] + result["negative_rows"]}) == result["positive"] + result["negative"],
            "raster duplicate fixture names")
    result["required_coverage"] = sorted(required)
    result["status"] = "PASS"
    save()
    print("Strict AVIF graph raster qualification PASS", json.dumps({k: v for k, v in result.items()
          if k not in ("rows", "negative_rows", "gui", "mutations")}, sort_keys=True), flush=True)
    return result
