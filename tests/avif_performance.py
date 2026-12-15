#!/usr/bin/env python3
"""Four bounded real AVIF performance fixtures with independent exact pixels.

The ordinary CI path requires the same-run AVIF reference SDK and its PASS
report. --local-system-ffmpeg is explicitly labelled LOCAL_PASS and cannot
produce the PASS fixture manifest accepted by the Windows release gate.
"""
import argparse
from array import array
import hashlib
import json
import math
import os
from pathlib import Path
import platform
import re
import subprocess
import sys

from avif_direct_qualification import color_reference, container_parts, traced_color_header
from heif_large_reference import exact_bgra
from verify_avif_real import native_frame_prefix_expected, native_sequence_expected

CASES = ((3840, 2160, 8), (3840, 2160, 10), (4000, 3000, 8), (4000, 3000, 10))
COLD = "first_decode_in_fresh_process_input_already_read"
SIMD = "not_applicable_no_avif_simd"


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def file_sha(path):
    with Path(path).open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def run(command, *, env=None, timeout=600):
    result = subprocess.run(list(map(str, command)), capture_output=True, env=env, timeout=timeout)
    require(result.returncode == 0, str(command[0]) + " exit " + str(result.returncode) + ": " +
            result.stderr.decode(errors="replace")[-4000:])
    return result


def fingerprint(executable, env):
    executable = Path(executable).resolve()
    version = run([executable, "-version"], env=env).stdout.decode()
    linkage = re.sub(r"\s+\(0x[0-9a-fA-F]+\)", "", run(["ldd", executable], env=env).stdout.decode())
    require("not found" not in linkage, "reference tool has a missing library")
    libraries = {}
    for line in linkage.splitlines():
        match = re.search(r"=>\s+(/\S+)(?:\s|$)", line)
        if match and re.search(r"lib(?:aom|dav1d|avcodec|avformat|avutil|swscale)\.", line):
            path = Path(match.group(1)).resolve()
            libraries[str(path)] = file_sha(path)
    require(any("libaom." in name for name in libraries) and
            any("libdav1d." in name for name in libraries), "dual reference decoder linkage")
    return {"path": str(executable), "sha256": file_sha(executable), "version": version,
            "linked_libraries": libraries, "ldd": linkage}


def raw_planes(data, width, height, depth):
    sizes = (width * height, (width // 2) * (height // 2), (width // 2) * (height // 2))
    step = 1 if depth == 8 else 2
    require(len(data) == sum(sizes) * step, "independent raw plane byte count")
    result, offset = [], 0
    for count in sizes:
        values = array("B" if depth == 8 else "H")
        values.frombytes(memoryview(data)[offset:offset + count * step])
        if depth != 8 and sys.byteorder != "little":
            values.byteswap()
        require(len(values) == count and max(values) < (1 << depth), "independent sample range")
        result.append(values)
        offset += count * step
    return result


def fast_reference(raster, full):
    # Reuse the independently authored exact H.273 test oracle. Its six HEVC
    # chroma sitings are explicitly mapped from the three AV1 sitings; the
    # production AV1 color implementation is never called by this reference.
    w, h = raster["width"], raster["height"]
    planes = {p: ((w, h) if p == 0 else ((w + 1) // 2, (h + 1) // 2)) + (samples,)
              for p, samples in enumerate(raster["planes"])}
    return exact_bgra(planes, raster["depth"], 1, full, (1, 0, 2)[raster["location"]])


def check_fast_reference():
    checks = pixels = 0
    for depth in (8, 10):
        for full in (0, 1):
            for location in (0, 1, 2):
                w, h, state = 7, 5, 0x735c28a1
                planes = []
                for count in (w * h, ((w + 1) // 2) * ((h + 1) // 2), ((w + 1) // 2) * ((h + 1) // 2)):
                    samples = []
                    for _ in range(count):
                        state = (1664525 * state + 1013904223) & 0xffffffff
                        samples.append((state >> 8) % (1 << depth))
                    planes.append(samples)
                raster = {"depth": depth, "mono": 0, "sx": 1, "sy": 1, "width": w, "height": h,
                          "location": location, "planes": planes}
                require(fast_reference(raster, full) == color_reference(raster, (1, 1, 1, full)),
                        "fast H.273 oracle disagrees with independent AVIF Fraction oracle")
                checks += 1
                pixels += w * h
    require((checks, pixels) == (12, 420), "fast reference control count")
    return {"cases": checks, "pixels": pixels, "status": "PASS", "control": "AVIF Fraction oracle"}


def validate_measurement(measurement, row, metric):
    required = {"schema_version", "decoder", "simd_comparison", "cold_definition", "width", "height", "bytes",
                "input_sha256", "bgra_sha256", "read_ms", "first_decode_ms", "warm_median_ms", "warm_min_ms",
                "warm_max_ms", "megapixels_per_second", "peak_rss_kib", "memory_metric", "decode_ms"}
    require(set(measurement) == required and type(measurement["schema_version"]) is int and
            measurement["schema_version"] == 1 and all(type(measurement[key]) is int for key in ("width", "height", "bytes")),
            "benchmark schema")
    require(measurement["decoder"] == "native_avif_scalar" and measurement["simd_comparison"] == SIMD and
            measurement["cold_definition"] == COLD and measurement["memory_metric"] == metric, "benchmark method")
    require((measurement["width"], measurement["height"], measurement["bytes"]) ==
            (row["width"], row["height"], row["width"] * row["height"] * 4), "benchmark dimensions")
    require(measurement["input_sha256"] == row["sha256"] and
            measurement["bgra_sha256"] == row["reference_sha256"], "benchmark exact independent pixels")
    timings = measurement["decode_ms"]
    require(len(timings) == 3 and all(type(value) in (int, float) and math.isfinite(value) and
                                   0 < value <= 600000 for value in timings), "benchmark three finite timings")
    require(measurement["first_decode_ms"] == timings[0], "first decode timing identity")
    for key, expected in (("warm_median_ms", (timings[1] + timings[2]) / 2),
                          ("warm_min_ms", min(timings[1:])), ("warm_max_ms", max(timings[1:])),
                          ("megapixels_per_second", row["width"] * row["height"] / 1000 / ((timings[1] + timings[2]) / 2))):
        value = measurement[key]
        require(type(value) in (int, float) and math.isfinite(value) and
                math.isclose(value, expected, rel_tol=1e-9, abs_tol=1e-7), "benchmark derived metric " + key)
    require(type(measurement["peak_rss_kib"]) is int and 0 < measurement["peak_rss_kib"] <= 2 * 1024 * 1024,
            "benchmark process memory guard")
    require(type(measurement["read_ms"]) in (int, float) and math.isfinite(measurement["read_ms"]) and
            measurement["read_ms"] >= 0, "benchmark read timing")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--local-system-ffmpeg", type=Path)
    args = parser.parse_args()
    build, output = args.build.resolve(), args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    fixtures = output / "fixtures"
    fixtures.mkdir(exist_ok=True)
    revision = os.environ.get("GITHUB_SHA") or run(["git", "rev-parse", "HEAD"]).stdout.decode().strip()
    require(re.fullmatch(r"[a-f0-9]{40}|[a-f0-9]{64}", revision), "source revision")
    scope = "local_tool_validation" if args.local_system_ffmpeg else "same_run_reference_sdk"
    report = {"schema_version": 1, "status": "IN_PROGRESS", "revision": revision, "scope": scope,
              "run_id": os.environ.get("GITHUB_RUN_ID", "local"), "run_attempt": os.environ.get("GITHUB_RUN_ATTEMPT", "local"),
              "expected_count": 4, "platform": platform.platform(), "processor": platform.processor(),
              "cold_definition": COLD, "simd_comparison": SIMD, "rows": []}
    if Path("/proc/cpuinfo").is_file():
        report["processor"] = next((line.split(":", 1)[1].strip() for line in Path("/proc/cpuinfo").read_text().splitlines()
                                    if line.startswith("model name")), report["processor"])
    def save():
        (output / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    save()
    try:
        if not args.local_system_ffmpeg:
            require(re.fullmatch(r"[1-9][0-9]*", report["run_id"]) and
                    re.fullmatch(r"[1-9][0-9]*", report["run_attempt"]), "same-run workflow identity required")
        env = dict(os.environ)
        if args.local_system_ffmpeg:
            ff = args.local_system_ffmpeg.resolve()
            fp = ff.with_name("ffprobe")
        else:
            sdk = build / "avif-reference-sdk"
            env["LD_LIBRARY_PATH"] = (sdk / "loader-path.txt").read_text().strip()
            ff, fp = (sdk / "extracted/usr/bin" / name for name in ("ffmpeg", "ffprobe"))
        tools = {name: fingerprint(path, env) for name, path in (("ffmpeg", ff), ("ffprobe", fp))}
        require(tools["ffmpeg"]["version"].splitlines()[0].split()[2] ==
                tools["ffprobe"]["version"].splitlines()[0].split()[2], "reference tool version agreement")
        report["tools"] = tools
        if not args.local_system_ffmpeg:
            prerequisite_path = build / "avif-real/report.json"
            prerequisite = json.loads(prerequisite_path.read_text())
            require(prerequisite["status"] == "PASS" and prerequisite["revision"] == revision,
                    "same-run complete AVIF reference prerequisite")
            for name in tools:
                require(tools[name]["sha256"] == prerequisite["tools"][name]["sha256"] and
                        tools[name]["linked_libraries"] == prerequisite["tools"][name]["linked_libraries"],
                        "performance reference differs from qualified SDK")
            report["reference_report_sha256"] = file_sha(prerequisite_path)
        report["reference_control"] = check_fast_reference()
        benchmark = build / "avif_benchmark"
        require(benchmark.is_file(), "native benchmark missing")
        report["benchmark_sha256"] = file_sha(benchmark)
        contract = subprocess.run([str(benchmark)], capture_output=True, timeout=30)
        require(contract.returncode == 1 and not contract.stdout and b"usage: avif_benchmark INPUT" in contract.stderr,
                "native benchmark process contract")
        report["process_contract"] = "PASS"
        save()
        for width, height, depth in CASES:
            name = f"perf-{width}x{height}-d{depth}"
            report["active_case"] = name
            save()
            print("AVIF performance encoding", name, flush=True)
            fmt = "yuv420p" if depth == 8 else "yuv420p10le"
            path, source = fixtures / (name + ".avif"), output / (name + ".source.yuv")
            raw = run([ff, "-v", "error", "-f", "lavfi", "-i", f"testsrc2=size={width}x{height}:rate=1",
                       "-frames:v", "1", "-pix_fmt", fmt, "-f", "rawvideo", "-"], env=env).stdout
            require(len(raw) == width * height * 3 // 2 * (1 if depth == 8 else 2), "generated source geometry")
            source.write_bytes(raw)
            source_sha = sha(raw)
            del raw
            encode = [ff, "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", fmt,
                      "-s:v", f"{width}x{height}", "-r", "1", "-i", source, "-frames:v", "1",
                      "-vf", "setparams=range=limited:color_primaries=bt709:color_trc=bt709:colorspace=bt709",
                      "-c:v", "libaom-av1", "-cpu-used", "8", "-threads", "2", "-row-mt", "1",
                      "-still-picture", "1", "-crf", "32", "-b:v", "0", "-tiles", "2x2",
                      "-color_primaries", "bt709", "-color_trc", "bt709", "-colorspace", "bt709",
                      "-color_range", "tv", "-chroma_sample_location", "center", "-f", "avif", path]
            encoded = run(encode, env=env, timeout=900)
            (output / (name + ".encoder.log")).write_bytes(encoded.stderr)
            require(file_sha(source) == source_sha, "encoder changed raw input")
            source.unlink()
            data = path.read_bytes()
            config, color, payload = container_parts(data)
            require(color == (1, 1, 1, 0), "encoded container BT709 limited colour")
            ffprobe = json.loads(run([fp, "-v", "error", "-select_streams", "v:0", "-show_streams",
                                     "-of", "json", path], env=env).stdout)
            require(len(ffprobe["streams"]) == 1, "single independent video stream")
            stream = ffprobe["streams"][0]
            require((stream["width"], stream["height"], stream["pix_fmt"]) == (width, height, fmt),
                    "independent decoder geometry/depth")
            (output / (name + ".ffprobe.json")).write_text(json.dumps(ffprobe, indent=2) + "\n")
            context = {"width": width, "height": height}
            proof = traced_color_header(payload, context, fixtures, ff, env)
            trace_path = fixtures / proof["trace_file"]
            proof["ivf_file"] = trace_path.with_suffix(".ivf").name
            proof["ivf_sha256"] = file_sha(fixtures / proof["ivf_file"])
            sequence = native_sequence_expected(trace_path, config, fmt, 0, 1)
            frame = native_frame_prefix_expected(trace_path, sequence, payload)
            require(proof["color"] == [1, 1, 1, 0] and proof["profile"] == 0 and proof["chroma_position"] == 0,
                    "independent actual bitstream colour")
            require(sequence["max_width"] == width and sequence["max_height"] == height and
                    sequence["depth"] == depth and sequence["mono"] == 0 and (sequence["sx"], sequence["sy"]) == (1, 1) and
                    frame["upscaled_width"] == width and frame["height"] == height, "independent sequence/frame dimensions")
            require(((config[2] >> 6) & 1) == int(depth > 8) and ((config[2] >> 5) & 1) == 0 and
                    ((config[2] >> 2) & 7) == 3 and config[1] >> 5 == 0, "av1C depth/profile/chroma")
            reference = None
            decoder_hashes = {}
            for decoder in ("libdav1d", "libaom-av1"):
                decoded = run([ff, "-v", "error", "-threads", "1", "-c:v", decoder, "-i", path,
                               "-map", "0:v:0", "-frames:v", "1", "-pix_fmt", fmt, "-f", "rawvideo", "-"],
                              env=env).stdout
                decoder_hashes[decoder] = sha(decoded)
                if reference is None:
                    reference = decoded
                else:
                    require(decoded == reference, "large picture dual-decoder sample disagreement")
                del decoded
            planes = raw_planes(reference, width, height, depth)
            yuv_name = name + ".reference.yuv"
            (fixtures / yuv_name).write_bytes(reference)
            require(len(set(decoder_hashes.values())) == 1, "dual-decoder proof")
            raster = {"width": width, "height": height, "depth": depth, "location": proof["chroma_position"], "planes": planes}
            expected = fast_reference(raster, False)
            del planes, raster
            bgra_name = name + ".reference.bgra"
            (fixtures / bgra_name).write_bytes(expected)
            row = {"file": path.name, "sha256": sha(data), "source_raw_sha256": source_sha, "encoded_bytes": len(data),
                   "width": width, "height": height, "depth": depth, "pixel_format": fmt, "color": list(color),
                   "obu_sha256": sha(payload), "config_sha256": sha(config), "header_proof": proof,
                   "reference_yuv_file": yuv_name, "reference_yuv_bytes": len(reference),
                   "reference_yuv_sha256": sha(reference), "decoder_sha256": decoder_hashes,
                   "reference_file": bgra_name, "reference_bytes": len(expected), "reference_sha256": sha(expected),
                   "encode_command": list(map(str, encode)), "status": "FAIL"}
            del reference, expected, data, payload
            report["rows"].append(row)
            save()
            print("AVIF performance native benchmark", name, flush=True)
            process = run([benchmark, path], timeout=1800)
            (output / (name + ".benchmark.json")).write_bytes(process.stdout)
            (output / (name + ".benchmark.log")).write_bytes(process.stderr)
            measurement = json.loads(process.stdout)
            validate_measurement(measurement, row, "linux_vm_hwm")
            require(file_sha(path) == row["sha256"], "benchmark changed encoded source")
            row.update(measurement=measurement, status="PASS")
            report.pop("active_case", None)
            save()
            print("AVIF performance", name, json.dumps(measurement, sort_keys=True), flush=True)
        require(len(report["rows"]) == 4 and all(row["status"] == "PASS" for row in report["rows"]) and
                {(row["width"], row["height"], row["depth"]) for row in report["rows"]} == set(CASES),
                "exact mandatory large fixture coverage")
        require(file_sha(benchmark) == report["benchmark_sha256"], "benchmark binary changed during qualification")
        report["status"] = "LOCAL_PASS" if args.local_system_ffmpeg else "PASS"
        save()
        manifest = {key: report[key] for key in ("schema_version", "status", "revision", "scope", "run_id", "run_attempt", "expected_count",
                                                 "cold_definition", "simd_comparison", "reference_control", "process_contract")}
        (fixtures / "reference-report.json").write_bytes((output / "report.json").read_bytes())
        manifest.update(files=report["rows"], report_file="reference-report.json", report_sha256=file_sha(output / "report.json"))
        (fixtures / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
        print("AVIF performance qualification", report["status"], "4/4 exact, first+2 warm decodes, no speedup claim", flush=True)
    except Exception as error:
        report.update(status="FAIL", error=repr(error))
        save()
        raise


if __name__ == "__main__":
    main()
