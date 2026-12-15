"""Select fast CI only for changes isolated from the last full PASS."""
import re
import subprocess
import sys

BASE = "e33fd61e86b8ad04b0393e6059870e43364febd9c29df7dad0f7c565b50407e9"

def git(*args):
    return subprocess.check_output(["git", *args], stderr=subprocess.STDOUT)

def normalized_cmake(raw):
    out=[]
    for line in raw.decode("utf-8").splitlines():
        if re.fullmatch(r"(?:add_executable\(av1_[a-z0-9_]+ (?:tests|tools)/av1_[a-z0-9_]+\.cpp\)|target_link_libraries\(av1_[a-z0-9_]+ PRIVATE cpv_codec\)|add_test\(NAME native_av1_[a-z0-9_]+ COMMAND av1_[a-z0-9_]+\))",line):
            continue
        if line.startswith("add_library(cpv_codec STATIC "):
            line=re.sub(r" src/av1_[a-z0-9_]+\.cpp(?= |$)","",line)
        out.append(line)
    return "\n".join(out)

def classify():
    if sys.argv[1] != "push":
        return "full","manual qualification"
    names=git("diff","--name-only","--no-renames","-z",BASE,"HEAD").decode("utf-8").split("\0")
    for path in filter(None,names):
        if path in {"CMakeLists.txt",".github/workflows/build.yml","tests/av1_ci_scope.py","README.md","tests/verify_avif_real.py","tests/verify_avif_real_windows.ps1","tests/build_avif_reference_sdk.sh"}:
            continue
        if path.startswith("docs/") or re.fullmatch(r"(?:src|tests|tools)/av1_[a-z0-9_]+\.(?:cpp|hpp|py)",path):
            continue
        return "full","shared or unclassified path "+path
    if normalized_cmake(git("show",BASE+":CMakeLists.txt"))!=normalized_cmake(git("show","HEAD:CMakeLists.txt")):
        return "full","non-AV1 CMake changes"
    return "fast","isolated AV1 changes since last full PASS"

if __name__=="__main__":
    try:
        mode,reason=classify()
    except Exception as error:
        mode,reason="full","unable to establish isolation: "+str(error)
    print("CI qualification mode:",mode,"—",reason,file=sys.stderr)
    print(mode)
