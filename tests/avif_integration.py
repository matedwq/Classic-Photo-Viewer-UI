#!/usr/bin/env python3
"""Replay independently qualified AVIF files through production decode_image.

The dispatch probe writes little-endian width/height followed by BGRA. Expected
pixels come only from the mandatory direct and graph reference manifests.
The fixture-side Linux report binds the Windows replay to the same workflow
run, source revision and manifest bytes; a later Windows rerun is permitted.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import struct
import subprocess
import tempfile


DIRECT_COUNT = 96
RASTER_COUNT = 81
NEGATIVE_COUNT = 59
DISPLAY_CASES = {"raster-reject-" + name + ".avif" for name in
                 ("fractional-clap-origin", "nonzero-clap-origin", "conflicting-grid-color", "alpha-limited-range")}
DISPLAY_COUNT = RASTER_COUNT + len(DISPLAY_CASES)
REJECT_COUNT = NEGATIVE_COUNT - len(DISPLAY_CASES)
MAX_BYTES = 256 * 1024 * 1024
MAX_PIXELS = 64 * 1024 * 1024


def require(condition, message):
    if not condition:
        raise RuntimeError("AVIF production integration: " + message)


def digest(path):
    value = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            value.update(chunk)
    return value.hexdigest()


def valid_hash(value):
    return isinstance(value, str) and re.fullmatch(r"[0-9a-f]{64}", value) is not None


def integer(value, minimum, maximum, message):
    require(type(value) is int and minimum <= value <= maximum, message)
    return value


def fixture(root, row):
    name = row.get("file")
    require(isinstance(name, str) and re.fullmatch(r"[a-z0-9][a-z0-9.-]*\.avif", name),
            "unsafe fixture filename")
    require(valid_hash(row.get("sha256")), "invalid fixture SHA256")
    path = root / name
    require(path.is_file() and not path.is_symlink() and path.resolve().parent == root,
            "missing or indirect fixture " + name)
    integer(path.stat().st_size, 1, MAX_BYTES, "encoded size " + name)
    require(digest(path) == row["sha256"], "fixture SHA256 " + name)
    return path


def positive_contract(row):
    require(row.get("status") == "EXACT", "unqualified positive row")
    width = integer(row.get("width"), 1, 65536, "positive width")
    height = integer(row.get("height"), 1, 65536, "positive height")
    size = integer(row.get("bytes"), 4, MAX_BYTES, "positive byte count")
    require(width * height <= MAX_PIXELS and size == width * height * 4,
            "positive raster size")
    require(valid_hash(row.get("reference_sha256")) and
            row.get("native_sha256") == row["reference_sha256"], "positive independent raster proof")


def manifest_cases(manifest):
    cases, seen = [], set()
    for group, expected in (("avif_direct", DIRECT_COUNT), ("avif_raster", RASTER_COUNT)):
        section = manifest[group]
        require(section.get("status") == "PASS" and section.get("positive") == expected and
                len(section["rows"]) == expected, group + " mandatory positive coverage")
        require(section.get("required_coverage") and
                set(section["required_coverage"]) <= set(section["coverage"]), group + " feature coverage")
        for row in section["rows"]:
            positive_contract(row)
            require(row["file"] not in seen, "duplicate fixture " + row["file"])
            seen.add(row["file"])
            cases.append((group, "positive", row))
    section = manifest["avif_raster"]
    require(section.get("negative") == NEGATIVE_COUNT and len(section["negative_rows"]) == NEGATIVE_COUNT,
            "mandatory graph negative coverage")
    classifications = set()
    for row in section["negative_rows"]:
        require(row.get("exit") in (2, 3), "invalid strict negative classification")
        require(row["file"] not in seen, "duplicate fixture " + row["file"])
        seen.add(row["file"])
        classifications.add(row["exit"])
        if row["file"] in DISPLAY_CASES:
            require(valid_hash(row["reference_sha256"]) and
                    0 < row["width"] * row["height"] * 4 == row["bytes"] <= MAX_BYTES,
                    "independent display reference")
            cases.append(("avif_raster", "positive", row))
        else:
            cases.append(("avif_raster", "negative", row))
    require(classifications == {2, 3}, "malformed and unsupported controls required")
    return cases


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("--fixtures", type=Path)
    parser.add_argument("--reference-report", type=Path)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--local-fixture-replay", action="store_true",
                        help="explicit local replay; never accepted as same-run Windows evidence")
    args = parser.parse_args()
    build = args.build.resolve()
    fixtures = (args.fixtures or build / "avif-real/fixtures").resolve()
    output = (args.output or build / "avif-integration").resolve()
    reference_path = (args.reference_report or build / "av1-residual-audit/report.json").resolve()
    output.mkdir(parents=True, exist_ok=True)
    report_path, replay_path = output / "report.json", fixtures / "avif-integration-linux.json"
    require(output != fixtures, "report directory must differ from fixture directory")
    revision = os.environ.get("GITHUB_SHA") or subprocess.run(
        ["git", "rev-parse", "HEAD"], check=True, capture_output=True, text=True).stdout.strip()
    report = {"schema_version": 1, "status": "IN_PROGRESS", "revision": revision,
              "scope": "local_fixture_replay" if args.local_fixture_replay else "same_run_reference_sdk",
              "run_id": os.environ.get("GITHUB_RUN_ID", ""),
              "run_attempt": os.environ.get("GITHUB_RUN_ATTEMPT", ""),
              "platform": platform.platform(), "direct_positive": 0, "raster_positive": 0,
              "positive": 0, "negative": 0, "pixels": 0, "bytes": 0, "rows": []}

    def save():
        text = json.dumps(report, indent=2) + "\n"
        report_path.write_text(text)
        # Write IN_PROGRESS/FAIL too, so a failed rerun cannot leave a stale PASS.
        if fixtures.is_dir():
            replay_path.write_text(text)

    save()
    try:
        require(re.fullmatch(r"[0-9a-f]{40}|[0-9a-f]{64}", revision), "source revision")
        if args.local_fixture_replay:
            require(os.environ.get("GITHUB_ACTIONS", "").lower() != "true",
                    "local replay is forbidden in GitHub Actions")
        else:
            require(re.fullmatch(r"[1-9][0-9]*", report["run_id"]) and
                    re.fullmatch(r"[1-9][0-9]*", report["run_attempt"]), "workflow run identity")
        manifest_path = fixtures / "manifest.json"
        manifest = json.loads(manifest_path.read_text())
        reference = json.loads(reference_path.read_text())
        report["fixture_revision"] = manifest["revision"]
        require(reference.get("status") == "PASS" and reference.get("revision") == manifest["revision"],
                "qualified reference report revision/status")
        if not args.local_fixture_replay:
            require(manifest["revision"] == revision, "same-run reference source revision")
        for group in ("avif_direct", "avif_raster"):
            require(reference.get(group) == manifest.get(group) and manifest.get(group) is not None,
                    "reference report/manifest disagreement " + group)
        report["fixture_manifest_sha256"] = digest(manifest_path)
        report["reference_report_sha256"] = digest(reference_path)
        cases = manifest_cases(manifest)
        probe = build / "webp_dispatch_probe"
        require(probe.is_file(), "production dispatch probe missing")
        report["probe_sha256"] = digest(probe)
        # Validate the complete input list before invoking any decoder.
        sources = [fixture(fixtures, row) for _, _, row in cases]
        save()
        with tempfile.TemporaryDirectory(prefix="dispatch-", dir=output) as temporary:
            for index, ((group, kind, expected), source) in enumerate(zip(cases, sources)):
                row = {"group": group, "kind": kind, "file": expected["file"],
                       "sha256": expected["sha256"], "encoded_bytes": source.stat().st_size,
                       "status": "FAIL", "expected_exit": 0 if kind == "positive" else 1}
                report["rows"].append(row)
                target = Path(temporary) / (str(index) + ".bgra")
                try:
                    process = subprocess.run([str(probe), str(source), str(target)],
                                             capture_output=True, timeout=120)
                    row["exit"] = process.returncode
                    row["source_immutable"] = (source.stat().st_size == row["encoded_bytes"] and
                                                digest(source) == expected["sha256"])
                    require(row["source_immutable"], "source modified " + expected["file"])
                    require(process.returncode == row["expected_exit"] and not process.stdout,
                            expected["file"] + " process contract: " + process.stderr.decode(errors="replace")[-1500:])
                    if kind == "negative":
                        row["strict_exit"] = expected["exit"]
                        row["no_output"] = not target.exists()
                        row["error"] = process.stderr.decode(errors="replace")[-1500:]
                        require(row["no_output"] and process.stderr, "negative output/diagnostic " + expected["file"])
                        report["negative"] += 1
                    else:
                        require(not process.stderr and target.is_file() and
                                target.stat().st_size == 8 + expected["bytes"], "complete output " + expected["file"])
                        with target.open("rb") as stream:
                            dimensions = struct.unpack("<II", stream.read(8))
                            pixels = hashlib.sha256()
                            for chunk in iter(lambda: stream.read(1024 * 1024), b""):
                                pixels.update(chunk)
                        require(dimensions == (expected["width"], expected["height"]) and
                                pixels.hexdigest() == expected["reference_sha256"], "independent BGRA " + expected["file"])
                        row.update(width=dimensions[0], height=dimensions[1], bytes=expected["bytes"],
                                   reference_sha256=expected["reference_sha256"], pixels_sha256=pixels.hexdigest())
                        report["positive"] += 1
                        report["direct_positive" if group == "avif_direct" else "raster_positive"] += 1
                        report["pixels"] += dimensions[0] * dimensions[1]
                        report["bytes"] += expected["bytes"]
                    row["status"] = "PASS"
                except Exception as error:
                    row["error"] = str(error)
                    raise
                finally:
                    save()
                    target.unlink(missing_ok=True)
                if (index + 1) % 32 == 0:
                    print("AVIF production integration:", index + 1, "/", len(cases), "PASS", flush=True)
        require(digest(manifest_path) == report["fixture_manifest_sha256"] and
                digest(reference_path) == report["reference_report_sha256"] and
                digest(probe) == report["probe_sha256"], "reference manifest/report or probe changed during replay")
        require(all(digest(path) == row["sha256"] for path, (_, _, row) in zip(sources, cases)),
                "fixture source changed after replay")
        require(report["direct_positive"] == DIRECT_COUNT and report["raster_positive"] == DISPLAY_COUNT and
                report["negative"] == REJECT_COUNT and report["positive"] == DIRECT_COUNT + DISPLAY_COUNT,
                "complete production coverage")
        report["status"] = "PASS"
        print("AVIF production decode_image PASS:", report["positive"], "exact BGRA,", report["negative"],
              "rejected without output,", report["pixels"], "pixels; sources immutable;", report["scope"], flush=True)
    except Exception as error:
        report.update(status="FAIL", error=str(error))
        raise
    finally:
        save()


if __name__ == "__main__":
    main()
