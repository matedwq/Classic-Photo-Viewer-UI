"""Select focused AV1/AVIF CI for changes isolated from the last complete qualification."""
import hashlib
import re
import subprocess
import sys

# Promoted after the successful 0.0.5 composite FULL qualification and publication.
BASE = "dfc41cfd0c0f8250475241a557405c2f768da162eba16a6897fe26e9f1be5ed1"
SCOPED_NAME = r"(?:av1|avif)_[a-z0-9_]+"

def git(*args):
    return subprocess.check_output(["git", *args], stderr=subprocess.STDOUT)

def normalized_cmake(raw):
    out=[]
    for line in raw.decode("utf-8").splitlines():
        if re.fullmatch(rf"(?:add_executable\({SCOPED_NAME} (?:tests|tools)/{SCOPED_NAME}\.cpp\)|target_link_libraries\({SCOPED_NAME} PRIVATE cpv_codec\)|add_test\(NAME native_{SCOPED_NAME} COMMAND {SCOPED_NAME}\))",line):
            continue
        if line.startswith("add_library(cpv_codec STATIC "):
            line=re.sub(rf" src/{SCOPED_NAME}\.cpp(?= |\)|$)","",line)
        out.append(line)
    return "\n".join(out)

def qualified_inspection_count_fix():
    # Exact CPV_VISUAL_PROBE copy exercised by the pinned Windows continuation.
    for revision, expected in (
        (BASE, "53044b2f2de575129f4564e5fdc2d2ad428ddcc47c9974e17e0fc888fb99674b"),
        ("HEAD", "5774eff4f7c34c4b37a6818f68d3f166a9bae9ec26bc0a3a70cd15c8853b3a61"),
    ):
        if not re.fullmatch(rb"100644 blob [0-9a-f]{64}\tsrc/main\.cpp\n",
                            git("ls-tree", revision, "--", "src/main.cpp")):
            return False
        if hashlib.sha256(git("show", revision+":src/main.cpp")).hexdigest()!=expected:
            return False
    return True

def classify(event):
    if event != "push":
        return "full","manual qualification"
    if not re.fullmatch(r"[0-9a-f]{64}",BASE):
        return "full","invalid full-qualification baseline"
    names=git("diff","--name-only","--no-renames","-z",BASE,"HEAD").decode("utf-8").split("\0")
    for path in filter(None,names):
        if path == "src/main.cpp":
            if qualified_inspection_count_fix():
                continue
            return "full","unqualified main.cpp change"
        if path in {"CMakeLists.txt",".github/workflows/build.yml","tests/av1_ci_scope.py","README.md","tests/verify_avif_real.py","tests/verify_avif_real_windows.ps1","tests/build_avif_reference_sdk.sh","tests/publish_stable.ps1",".github/workflows/release-0.0.5-publish.yml"}:
            continue
        if (path.startswith("docs/") or re.fullmatch(rf"(?:src|tests|tools)/{SCOPED_NAME}\.(?:cpp|hpp|py)",path) or
            re.fullmatch(r"tests/(?:avif_|verify_avif_)[a-z0-9_]+\.ps1",path)):
            continue
        return "full","shared or unclassified path "+path
    if normalized_cmake(git("show",BASE+":CMakeLists.txt"))!=normalized_cmake(git("show","HEAD:CMakeLists.txt")):
        return "full","non-AV1/AVIF CMake changes"
    return "fast","isolated AV1/AVIF changes since last complete qualification"

if __name__=="__main__":
    if sys.argv[1:]==["--baseline"]:
        if not re.fullmatch(r"[0-9a-f]{64}",BASE):
            sys.exit("Invalid FULL baseline SHA-256")
        print(BASE)
        sys.exit(0)
    try:
        mode,reason=classify(sys.argv[1] if len(sys.argv)==2 else "")
    except Exception as error:
        mode,reason="full","unable to establish isolation: "+str(error)
    print("CI qualification mode:",mode,"—",reason,file=sys.stderr)
    print(mode)
