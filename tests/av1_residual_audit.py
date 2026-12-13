#!/usr/bin/env python3
"""Diagnostic only: compare exact quantized coefficients with a pinned dav1d.
No native pixel claim; mismatches remain recorded as MISMATCH, never PASS.
Only the test build tree contains the external decoder or instrumentation.
"""
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys

PIN = "12da134eb39c7889724a90286e8383312cc62d0e"
URL = "https://github.com/videolan/dav1d.git"

def require(ok, why):
    if not ok:
        raise RuntimeError(why)

def run(args, *, cwd=None, env=None, timeout=180, check=True):
    p = subprocess.run([str(a) for a in args], cwd=cwd, env=env,
                       capture_output=True, timeout=timeout)
    if check:
        require(p.returncode == 0, f"{args}: {p.returncode}: {p.stderr.decode(errors='replace')[-4000:]}")
    return p

def digest(data):
    return hashlib.sha256(data).hexdigest()

def patch(src):
    path = src / "src/recon_tmpl.c"
    s = path.read_text()
    def replace(old, new, count=1):
        nonlocal s
        require(s.count(old) == count, f"pinned source hook mismatch ({count}): {old}")
        s = s.replace(old, new)
    anchor = "static int decode_coefs(Dav1dTaskContext *const t,"
    helper = """/* Test-only CPV coefficient trace, column-major dav1d to AV1 raster. */
static void cpv_trace(const Dav1dTaskContext *const t, const int plane,
                      const TxfmInfo *const dim, const int type, const int eob,
                      const int *const values) {
    const int sx = plane && t->f->cur.p.layout != DAV1D_PIXEL_LAYOUT_I444;
    const int sy = plane && t->f->cur.p.layout == DAV1D_PIXEL_LAYOUT_I420;
    const int w = dim->w * 4, h = dim->h * 4;
    const int cw = imin(w, 32), ch = imin(h, 32);
    printf("TX %d %d %d %d %d %d %d", plane, t->by >> sy, t->bx >> sx,
           w, h, type == WHT_WHT ? DCT_DCT : type, eob);
    for (int y = 0; y < ch; y++)
        for (int x = 0; x < cw; x++)
            printf(" %d", values[x * ch + y]);
    putchar('\\n');
}

"""
    replace(anchor, helper + anchor)
    anchor = "    const int tx_ctx = t_dim->ctx * 2 + chroma;"
    replace(anchor, anchor + "\n    int cpv_values[1024] = {0};")
    anchor = "        return -1;\n    }\n\n    // transform type"
    replace(anchor, "        cpv_trace(t, plane, t_dim, DCT_DCT, 0, cpv_values);\n" + anchor)
    anchor = "        cf[0] = (coef) apply_sign_bool(dc_dq, dc_sign);"
    replace(anchor, "        cpv_values[0] = dc_sign ? -(int)dc_tok : (int)dc_tok;\n" + anchor, 2)
    anchor = "                cf[rc] = (coef) apply_sign_bool(dq_sat, sign);"
    replace(anchor, "                cpv_values[rc] = sign ? -(int)tok : (int)tok;\n" + anchor)
    anchor = "                cf[rc] = (coef) apply_sign_bool(dq, sign);"
    replace(anchor, "                cpv_values[rc] = sign ? -(int)tok : (int)tok;\n" + anchor)
    anchor = "    return eob;\n}"
    replace(anchor, "    cpv_trace(t, plane, t_dim, *txtp, eob + 1, cpv_values);\n" + anchor)
    path.write_text(s)
    return digest(path.read_bytes())

def build_reference(root):
    src, build = root / "dav1d-source", root / "dav1d-build"
    src.mkdir()
    run(["git", "init", "-q", src])
    run(["git", "-C", src, "fetch", "--depth=1", "--no-tags", URL, PIN], timeout=180)
    run(["git", "-C", src, "checkout", "--detach", "FETCH_HEAD"])
    require(run(["git", "-C", src, "rev-parse", "HEAD"]).stdout.decode().strip() == PIN, "reference revision")
    patched = patch(src)
    # If required, extract build-tool packages into this run's build tree only.
    env = os.environ.copy()
    sdk = root / "tool-sdk"
    downloads = root / "tool-downloads"
    downloads.mkdir()
    for name, package in (("meson", "meson"), ("ninja", "ninja-build")):
        if not shutil.which(name, path=env.get("PATH")):
            run(["apt-get", "download", package], cwd=downloads)
            packages = sorted(downloads.glob(package + "_*.deb"))
            require(len(packages) == 1, "tool package resolution: " + package)
            run(["dpkg-deb", "-x", packages[0], sdk])
            env["PATH"] = str(sdk / "usr/bin") + os.pathsep + env.get("PATH", "")
            env["PYTHONPATH"] = str(sdk / "usr/lib/python3/dist-packages") + os.pathsep + env.get("PYTHONPATH", "")
    require(shutil.which("meson", path=env.get("PATH")) and shutil.which("ninja", path=env.get("PATH")), "build tools")
    run(["meson", "setup", build, src, "-Denable_asm=false", "-Denable_tests=false",
         "-Denable_tools=true", "-Ddefault_library=static", "-Dxxhash_muxer=disabled"],
        env=env, timeout=180)
    p = run(["meson", "compile", "-C", build, "-j", "4"], env=env, timeout=360)
    (root / "build.log").write_bytes(p.stdout + p.stderr)
    exe = build / "tools/dav1d"
    require(exe.is_file(), "reference executable")
    return exe, {"commit": PIN, "instrumented_source_sha256": patched,
                 "executable_sha256": digest(exe.read_bytes())}

def trace(raw, reference=False):
    rows = []
    for line in raw.decode("ascii").splitlines():
        if not line.startswith("TX "):
            if reference:
                raise RuntimeError("unexpected reference stdout: " + line[:120])
            require(line.startswith(("TILE ", "END ")) or line == "DONE", "native trace format")
            continue
        vals = list(map(int, line.split()[1:]))
        require(len(vals) >= 7, "trace header")
        p, r, c, w, h, t, eob = vals[:7]
        require(0 <= p <= 2 and r >= 0 and c >= 0 and w in (4,8,16,32,64) and h in (4,8,16,32,64)
                and 0 <= t <= 15 and 0 <= eob <= min(w,32)*min(h,32), "trace bounds")
        require(len(vals) == 7 + min(w,32)*min(h,32), "coefficient extent")
        require(all(-1048575 <= v <= 1048575 for v in vals[7:]), "coefficient magnitude")
        rows.append(vals)
    return rows

def compare(native, reference):
    def keyed(rows):
        out = {}
        for v in rows:
            k = tuple(v[:3])
            require(k not in out, "duplicate transform location: " + str(k))
            out[k] = v
        return out
    a, b = keyed(native), keyed(reference)
    match = sum(b.get(k) == v for k, v in a.items())
    first = None
    for k, v in a.items():
        want = b.get(k)
        if want != v:
            first = {"location": k, "native_header": v[:7], "reference_header": want[:7] if want else None}
            if want and v[:7] == want[:7]:
                i = next(i for i, (x,y) in enumerate(zip(v[7:],want[7:])) if x != y)
                first.update({"coefficient_index": i, "native": v[7+i], "reference": want[7+i]})
            break
    if first is None and len(a) != len(b):
        k = next(k for k in b if k not in a)
        first = {"location": k, "native_header": None, "reference_header": b[k][:7]}
    return {"native_transforms": len(a), "reference_transforms": len(b), "exact": match,
            "first_difference": first, "native_only": len(a.keys()-b.keys()),
            "reference_only": len(b.keys()-a.keys())}

def main():
    build = Path(sys.argv[1]).resolve()
    root = build / "av1-residual-audit"
    root.mkdir()
    fixtures = build / "avif-real/fixtures"
    manifest_path = fixtures / "manifest.json"
    manifest = json.loads(manifest_path.read_text())
    require(len(manifest["positive"]) == 31, "fixture count")
    report = {"status": "INFRASTRUCTURE_FAIL", "revision": manifest["revision"], "rows": []}
    def save():
        (root / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    try:
        exe, report["reference"] = build_reference(root)
        for item in manifest["positive"]:
            name = item["file"]
            require(Path(name).name == name and name.endswith(".avif"), "fixture name")
            src = fixtures / name
            require(digest(src.read_bytes()) == item["sha256"], "fixture hash")
            stem = root / src.stem
            obu = stem.with_suffix(".obu")
            run([build/"avif_container_probe", src, obu])
            payload = obu.read_bytes()
            require(digest(payload) == item["obu_sha256"], "OBU hash")
            ivf = stem.with_suffix(".ivf")
            w, h = item["expected"]["width"], item["expected"]["height"]
            ivf.write_bytes(struct.pack("<4sHH4sHHIIII", b"DKIF",0,32,b"AV01",w,h,1,1,1,0)
                            + struct.pack("<IQ",len(payload),0) + payload)
            ref = run([exe,"--threads","1","--framedelay","1","--demuxer","ivf",
                       "--muxer","null","-i",ivf,"-o","/dev/null"], timeout=90)
            reference = trace(ref.stdout, True)
            require(reference, "empty independent reference trace: " + name)
            native = run([build/"av1_residual_trace_probe",obu], check=False, timeout=90)
            require(native.returncode in (0,2,3), "native probe crash: " + name)
            require((native.stdout.rstrip().endswith(b"DONE")) == (native.returncode == 0), "native completion flag")
            nrows = trace(native.stdout)
            result = compare(nrows,reference)
            result.update({"file":name,"native_exit":native.returncode,
                           "native_error":native.stderr.decode(errors="replace")[-1000:],
                           "native_sha256":digest(native.stdout),
                           "reference_sha256":digest(ref.stdout)})
            result["status"] = "EXACT" if native.returncode == 0 and result["first_difference"] is None else "MISMATCH"
            item["residual_audit"] = {"exit":native.returncode,"sha256":result["native_sha256"],"status":result["status"]}
            report["rows"].append(result)
            stem.with_suffix(".native.txt").write_bytes(native.stdout)
            stem.with_suffix(".reference.txt").write_bytes(ref.stdout)
            stem.with_suffix(".native-error.txt").write_bytes(native.stderr)
            obu.unlink()
            ivf.unlink()
            save()
            print(name, result["status"], result["exact"], "/", result["reference_transforms"], flush=True)
        require(len(report["rows"]) == 31, "incomplete audit")
        report["exact_files"] = sum(x["status"] == "EXACT" for x in report["rows"])
        report["status"] = "AUDIT_COMPLETE"  # infrastructure only, not qualification
        manifest_path.write_text(json.dumps(manifest,indent=2)+"\n")
        print("Residual audit complete:", report["exact_files"], "/31 exact files; mismatch is not qualification PASS", flush=True)
    except Exception as e:
        report["error"] = str(e)
        raise
    finally:
        save()

if __name__ == "__main__":
    main()
