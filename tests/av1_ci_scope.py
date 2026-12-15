"""Select focused AV1/AVIF CI for changes isolated from the last full PASS."""
import re
import subprocess
import sys

BASE = "e33fd61e86b8ad04b0393e6059870e43364febd9c29df7dad0f7c565b50407e9"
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

def classify(event):
    if event != "push":
        return "full","manual qualification"
    if not re.fullmatch(r"[0-9a-f]{64}",BASE):
        return "full","invalid full-qualification baseline"
    names=git("diff","--name-only","--no-renames","-z",BASE,"HEAD").decode("utf-8").split("\0")
    for path in filter(None,names):
        if path in {"CMakeLists.txt",".github/workflows/build.yml","tests/av1_ci_scope.py","README.md","tests/verify_avif_real.py","tests/verify_avif_real_windows.ps1","tests/build_avif_reference_sdk.sh"}:
            continue
        if (path.startswith("docs/") or re.fullmatch(rf"(?:src|tests|tools)/{SCOPED_NAME}\.(?:cpp|hpp|py)",path) or
            re.fullmatch(r"tests/(?:avif_|verify_avif_)[a-z0-9_]+\.ps1",path)):
            continue
        return "full","shared or unclassified path "+path
    if normalized_cmake(git("show",BASE+":CMakeLists.txt"))!=normalized_cmake(git("show","HEAD:CMakeLists.txt")):
        return "full","non-AV1/AVIF CMake changes"
    return "fast","isolated AV1/AVIF changes since last full PASS"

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
