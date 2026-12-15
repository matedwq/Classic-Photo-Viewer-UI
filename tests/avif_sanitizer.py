#!/usr/bin/env python3
"""Bounded ASan/UBSan replay of independently qualified AVIF and mutations.

Known positives retain exact reference hashes and known negatives retain their
exception category. Mutations may decode or reject, but a crash, timeout,
sanitizer diagnostic or unexpected exception is always a gate failure.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import subprocess


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def checked_fixture(fixtures, row):
    require(re.fullmatch(r"[a-z0-9-]+\.avif", row["file"]) and
            re.fullmatch(r"[a-f0-9]{64}", row["sha256"]), "fixture name/hash syntax")
    path = fixtures / row["file"]
    data = path.read_bytes()
    require(len(data) <= 2 * 1024 * 1024 and sha(data) == row["sha256"], "bounded immutable sanitizer input")
    return path, data


def select_rows(rows, count, required, forced=()):
    by_name = {row["file"]: row for row in rows}
    require(len(by_name) == len(rows), "unique source cases")
    require(all(name in by_name for name in forced), "mandatory sanitizer regression case absent")
    selected = [by_name[name] for name in forced]
    coverage = set().union(*(set(row["coverage"]) for row in selected)) if selected else set()
    while not required <= coverage:
        candidates = [row for row in rows if row not in selected]
        require(candidates, "sanitizer coverage candidates exhausted")
        candidate = min(candidates, key=lambda row: (-len(set(row["coverage"]) & (required - coverage)), row["file"]))
        require(set(candidate["coverage"]) & (required - coverage), "sanitizer missing coverage " + str(sorted(required - coverage)))
        selected.append(candidate)
        coverage.update(candidate["coverage"])
    require(len(selected) <= count, "sanitizer bounded selection exceeded")
    for row in sorted(rows, key=lambda item: item["file"]):
        if len(selected) == count:
            break
        if row not in selected:
            selected.append(row)
    require(len(selected) == count, "sanitizer exact subset count")
    return selected


def instrumentation(probe, commands_path):
    commands = json.loads(commands_path.read_text())
    repository = Path(__file__).resolve().parent.parent
    source = repository / "src"
    production = {path.resolve() for pattern in ("av1_*.cpp", "avif_*.cpp") for path in source.glob(pattern)}
    shared = {(source / name).resolve() for name in
              ("heif_items.cpp", "heif_properties.cpp", "heif_typed.cpp", "heif_raster.cpp", "bmff.cpp")}
    required = production | shared | {(repository / "tools/avif_sanitize_probe.cpp").resolve()}
    require({"avif_container.cpp", "avif_direct.cpp", "avif_transform.cpp", "avif_raster.cpp",
             "av1_reconstruct.cpp", "av1_color.cpp"} <= {path.name for path in production},
            "authoritative native AV1/AVIF source inventory unavailable")
    checked = set()
    for row in commands:
        path = Path(row["file"])
        if not path.is_absolute():
            path = Path(row["directory"]) / path
        path = path.resolve()
        if path not in required:
            continue
        arguments = row.get("arguments") or shlex.split(row["command"])
        enabled = set()
        for value in arguments:
            if value.startswith("-fsanitize="):
                enabled.update(value.partition("=")[2].split(","))
            elif value.startswith("-fno-sanitize="):
                disabled = set(value.partition("=")[2].split(","))
                enabled = set() if "all" in disabled else enabled - disabled
        require({"address", "undefined"} <= enabled and "-fno-sanitize-recover=all" in arguments and
                not any(value.startswith("-fsanitize-recover=") for value in arguments),
                "source not compiled with strict ASan/UBSan: " + path.name)
        checked.add(path)
    require(required <= checked, "missing production sanitizer compilation evidence: " +
            ", ".join(sorted(path.name for path in required - checked)))
    linkage = subprocess.run(["ldd", str(probe)], capture_output=True, text=True, timeout=30)
    require(linkage.returncode == 0 and "not found" not in linkage.stdout and
            "libasan." in linkage.stdout and "libubsan." in linkage.stdout, "sanitizer runtime linkage")
    inventory = [{"file": path.relative_to(repository).as_posix(), "sha256": sha(path.read_bytes())}
                 for path in sorted(required)]
    return {"compile_commands_sha256": sha(commands_path.read_bytes()), "translation_units": sorted(path.name for path in checked),
            "production_av1_units": sum(path.name.startswith("av1_") for path in production),
            "production_avif_units": sum(path.name.startswith("avif_") for path in production),
            "source_inventory": inventory,
            "runtime_linkage": re.sub(r"\s+\(0x[0-9a-fA-F]+\)", "", linkage.stdout)}


def mutations(data):
    require(len(data) >= 256, "mutation seed size")
    result = []
    for size in (0, 1, 7, 8, 15, 16, 31, 32, len(data) // 4, len(data) // 2, len(data) - 1):
        result.append(("truncate-" + str(size), data[:size]))
    for position in (0, 3, 4, 7, 8, 11, 12, 15, 16, 23, 31):
        changed = bytearray(data)
        changed[position] ^= 0x80
        result.append(("header-bit-" + str(position), bytes(changed)))
    for position in (0, 8, 16, 24):
        for word in (0, 0xffffffff):
            changed = bytearray(data)
            changed[position:position + 4] = word.to_bytes(4, "big")
            result.append(("header-word-" + str(position) + "-" + str(word), bytes(changed)))
    result.append(("trailing-zero-box", data + b"\0" * 8))
    result.append(("payload-tail-bit", data[:-1] + bytes([data[-1] ^ 1])))
    require(len(result) == 32 and len({name for name, _ in result}) == 32 and
            all(changed != data for _, changed in result), "exact changed mutation corpus")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("probe", type=Path)
    parser.add_argument("fixtures", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--compile-commands", type=Path)
    parser.add_argument("--local-no-leaks", action="store_true",
                        help="host ptrace workaround, explicitly emits LOCAL_PASS, never release PASS")
    parser.add_argument("--local-fixture-replay", action="store_true",
                        help="local archived fixture provenance; requires --local-no-leaks and is forbidden in Actions")
    args = parser.parse_args()
    probe, fixtures, output = args.probe.resolve(), args.fixtures.resolve(), args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    commands_path = (args.compile_commands or probe.parent / "compile_commands.json").resolve()
    manifest_path = fixtures / "manifest.json"
    manifest = json.loads(manifest_path.read_text())
    revision = os.environ.get("GITHUB_SHA") or subprocess.check_output(["git", "rev-parse", "HEAD"], text=True).strip()
    report = {"schema_version": 1, "status": "IN_PROGRESS", "revision": revision,
              "fixture_revision": manifest["revision"], "local_fixture_replay": args.local_fixture_replay,
              "run_id": os.environ.get("GITHUB_RUN_ID", "local"), "run_attempt": os.environ.get("GITHUB_RUN_ATTEMPT", "local"),
              "scope": "local_no_leaks" if args.local_no_leaks else "address_undefined_and_leaks",
              "manifest_sha256": sha(manifest_path.read_bytes()), "probe_sha256": sha(probe.read_bytes()),
              "expected_counts": {"positive": 20, "negative": 28, "mutation": 64}, "rows": []}
    def save():
        (output / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    save()
    try:
        if not args.local_no_leaks:
            require(re.fullmatch(r"[1-9][0-9]*", report["run_id"]) and
                    re.fullmatch(r"[1-9][0-9]*", report["run_attempt"]), "sanitizer workflow identity required")
        require(re.fullmatch(r"[a-f0-9]{40}|[a-f0-9]{64}", manifest["revision"]), "fixture source revision syntax")
        if args.local_fixture_replay:
            require(args.local_no_leaks and os.environ.get("GITHUB_ACTIONS", "").lower() != "true",
                    "archived sanitizer replay is only allowed for explicit local no-leaks validation")
        else:
            require(manifest["revision"] == revision, "same-run sanitizer corpus revision")
        report["instrumentation"] = instrumentation(probe, commands_path)
        env = dict(os.environ)
        env["ASAN_OPTIONS"] = "halt_on_error=1:abort_on_error=1:detect_leaks=" + ("0" if args.local_no_leaks else "1")
        env["UBSAN_OPTIONS"] = "halt_on_error=1:print_stacktrace=1"
        report["options"] = {name: env[name] for name in ("ASAN_OPTIONS", "UBSAN_OPTIONS")}
        contract = subprocess.run([str(probe)], capture_output=True, env=env, timeout=30)
        require(contract.returncode == 1 and not contract.stdout and
                b"usage: avif_sanitize_probe direct|graph INPUT" in contract.stderr, "sanitizer probe process contract")
        report["process_contract"] = "PASS"
        direct, graph = manifest["avif_direct"], manifest["avif_raster"]
        require(direct["status"] == graph["status"] == "PASS" and direct["positive"] == len(direct["rows"]) == 96 and
                direct["negative"] == len(direct["negative_rows"]) == 51 and graph["positive"] == len(graph["rows"]) == 81 and
                graph["negative"] == len(graph["negative_rows"]) == 59, "qualified exact corpus counts")
        direct_required = {"depth-8", "depth-10", "depth-12", "mono", "layout-00", "layout-10", "layout-11",
                           "active-grain", "idat", "split-mdat"}
        graph_required = {"direct", "clap", "rotate-1", "mirror-0", "mirror-1", "transform-order", "rational-clap",
                          "square-pasp", "grid", "grid-cropped", "grid-repeated", "grid-order", "grid-global-chroma",
                          "alpha-direct", "alpha-grid", "alpha-colr-ignored", "alpha-before-transforms",
                          "independent-alpha-grid", "straight-alpha"}
        positives = [("direct", row) for row in select_rows(direct["rows"], 8, direct_required)]
        positives += [("graph", row) for row in select_rows(graph["rows"], 12, graph_required)]
        direct_negative_required = {"malformed", "unsupported", "range-conflict", "cicp-conflict", "hdr", "icc"}
        graph_negative_required = {"malformed", "unsupported", "graph-rejection", "geometry-rejection", "budget-rejection"}
        forced = tuple("raster-reject-" + label + ".avif" for label in (
            "grid-self-cycle", "alpha-cycle", "grid-work-budget", "grid-tile-budget", "tile-bad-extent",
            "grid-truncated-payload", "alpha-premultiplied", "alpha-limited-range"))
        negatives = [("direct", row) for row in select_rows(direct["negative_rows"], 12, direct_negative_required)]
        negatives += [("graph", row) for row in select_rows(graph["negative_rows"], 16, graph_negative_required, forced)]
        report["required_coverage"] = {"direct_positive": sorted(direct_required), "graph_positive": sorted(graph_required),
                                       "direct_negative": sorted(direct_negative_required), "graph_negative": sorted(graph_negative_required)}
        save()

        def execute(mode, path, data, kind, expected=None):
            report["active_case"] = {"mode": mode, "file": path.name, "sha256": sha(data), "kind": kind}
            save()
            process = subprocess.run([str(probe), mode, str(path)], capture_output=True, env=env, timeout=120)
            error = process.stderr.decode(errors="replace")
            (output / (mode + "-" + path.stem + ".stderr.log")).write_bytes(process.stderr)
            require(not re.search(r"AddressSanitizer|LeakSanitizer|UndefinedBehaviorSanitizer|runtime error:|SUMMARY:.*Sanitizer",
                                  error, re.I), "sanitizer diagnostic: " + error[-6000:])
            require(process.returncode in (0, 2, 3), "sanitizer crash/unexpected exit " + str(process.returncode) + ": " + error[-4000:])
            record = {"file": path.name, "sha256": sha(data), "mode": mode, "kind": kind,
                      "exit": process.returncode, "status": "FAIL"}
            if process.returncode == 0:
                value = json.loads(process.stdout)
                require(set(value) == {"width", "height", "bytes", "bgra_sha256"} and
                        type(value["width"]) is int and type(value["height"]) is int and
                        0 < value["width"] <= 65536 and 0 < value["height"] <= 65536 and
                        value["bytes"] == value["width"] * value["height"] * 4 <= 256 * 1024 * 1024 and
                        re.fullmatch(r"[a-f0-9]{64}", value["bgra_sha256"]), "sanitizer successful raster schema")
                record["raster"] = value
            else:
                require(not process.stdout and error.startswith("INVALID: " if process.returncode == 2 else "UNSUPPORTED: "),
                        "sanitizer classified failure contract")
            if kind == "positive":
                require(expected["status"] == "EXACT" and expected["reference_sha256"] == expected["native_sha256"] and
                        expected["width"] * expected["height"] <= 1024 * 1024 and process.returncode == 0 and
                        record["raster"] == {"width": expected["width"], "height": expected["height"],
                                             "bytes": expected["bytes"], "bgra_sha256": expected["reference_sha256"]},
                        "sanitizer lost exact independently qualified positive")
            elif kind == "negative":
                require(expected["exit"] in (2, 3) and process.returncode == expected["exit"], "sanitizer negative classification changed")
            require(path.read_bytes() == data, "sanitizer modified source fixture")
            record.update(status="PASS", coverage=expected.get("coverage", []) if expected else [])
            report["rows"].append(record)
            report.pop("active_case", None)
            save()
            print("AVIF sanitizer", kind, mode, path.name, process.returncode, "PASS", flush=True)

        for mode, row in positives:
            path, data = checked_fixture(fixtures, row)
            execute(mode, path, data, "positive", row)
        for mode, row in negatives:
            path, data = checked_fixture(fixtures, row)
            execute(mode, path, data, "negative", row)
        seeds = [("direct", min((row for mode, row in positives if mode == "direct"), key=lambda row: (row["bytes"], row["file"]))),
                 ("graph", min((row for mode, row in positives if mode == "graph" and "alpha-grid" in row["coverage"]),
                               key=lambda row: (row["bytes"], row["file"])))]
        report["mutation_seeds"] = [{"mode": mode, "file": row["file"], "sha256": row["sha256"]} for mode, row in seeds]
        for mode, row in seeds:
            _, original = checked_fixture(fixtures, row)
            for label, data in mutations(original):
                path = output / ("mutation-" + mode + "-" + label + ".avif")
                path.write_bytes(data)
                execute(mode, path, data, "mutation")
        counts = {kind: sum(row["kind"] == kind for row in report["rows"]) for kind in report["expected_counts"]}
        require(counts == report["expected_counts"] and len(report["rows"]) == 112 and
                all(row["status"] == "PASS" for row in report["rows"]), "exact complete bounded sanitizer corpus")
        require(sha(probe.read_bytes()) == report["probe_sha256"] and sha(manifest_path.read_bytes()) == report["manifest_sha256"],
                "sanitizer binary/corpus identity changed during replay")
        report.update(status="LOCAL_PASS" if args.local_no_leaks else "PASS", counts=counts)
        save()
        print("AVIF sanitizer", report["status"], json.dumps(counts, sort_keys=True), flush=True)
    except Exception as error:
        report.update(status="FAIL", error=repr(error))
        save()
        raise


if __name__ == "__main__":
    main()
