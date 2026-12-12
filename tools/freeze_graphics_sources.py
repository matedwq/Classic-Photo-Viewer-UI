"""Freeze the already qualified artwork into a local, self-contained clean source tree."""
import argparse, hashlib, pathlib, re, shutil, struct, zlib

p = argparse.ArgumentParser()
p.add_argument("source", type=pathlib.Path)
p.add_argument("assets", type=pathlib.Path)
a = p.parse_args()
src, assets = a.source / "src", a.assets
packed = assets / "variants" / "dynamic" / "packed_graphics.hpp"
text = packed.read_text(encoding="utf-8")
if not re.search(r"method=5;", text):
    raise RuntimeError("expected qualified dynamic DEFLATE variant")
size = int(re.search(r"decoded_size=(\d+);", text)[1])
data = bytes(int(x, 16) for x in re.findall(r"0x([0-9a-fA-F]{2})", text.split("data[]={",1)[1].split("};",1)[0]))
decoded = zlib.decompress(data)
refs = [(int(x), int(y)) for x, y in re.findall(r"\{(\d+),(\d+)\}", text.split("assets[]={",1)[1])]
if len(decoded) != size or len(refs) != 119:
    raise RuntimeError("packed inventory mismatch")
for i,(offset,length) in enumerate(refs):
    files = list(assets.glob(f"graphics_{i}.*"))
    if len(files) != 1 or offset + length > len(decoded) or files[0].read_bytes() != decoded[offset:offset+length]:
        raise RuntimeError(f"original asset {i} mismatch")
shutil.copyfile(packed,src/"packed_graphics.hpp")
ico = (assets/"candidate.ico").read_bytes()
reserved,typ,count = struct.unpack_from("<HHH",ico)
if reserved or typ!=1 or not count or 6+16*count>len(ico):
    raise RuntimeError("invalid ICO")
for i in range(count):
    n,o = struct.unpack_from("<II",ico,6+16*i+8)
    if not n or o<6+16*count or o+n>len(ico):
        raise RuntimeError("invalid ICO frame")
encoded = zlib.compress(ico,9)
if zlib.decompress(encoded)!=ico:
    raise RuntimeError("ICO roundtrip failed")
lines = ["".join(f"0x{v:02x}," for v in encoded[i:i+24]) for i in range(0,len(encoded),24)]
(src/"packed_app_icon.hpp").write_text("#pragma once\n#include <cstdint>\nnamespace cpv::packed_app_icon {\ninline constexpr std::uint32_t decoded_size="+str(len(ico))+";\ninline constexpr std::uint8_t data[]={\n"+"\n".join(lines)+"\n};\n}\n",encoding="utf-8")
(src/"emit_app_icon.cpp").write_text('''#include "deflate.hpp"
#include "packed_app_icon.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
int wmain(int argc,wchar_t** argv){
    try{
        if(argc!=2)return 2;
        auto bytes=cpv::deflate::inflate_zlib(cpv::packed_app_icon::data,cpv::packed_app_icon::decoded_size);
        std::ofstream out(std::filesystem::path(argv[1]),std::ios::binary|std::ios::trunc);
        out.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
        out.close();
        return out?0:3;
    }catch(const std::exception& e){std::cerr<<e.what()<<"\\n";return 4;}
}
''',encoding="utf-8")
cm = a.source/"CMakeLists.txt"
s = cm.read_text(encoding="utf-8")
old = '''  set(CPV_ORIGINAL_ICON "" CACHE FILEPATH "Locally generated original ICO")
  set(CPV_EMBEDDED_GRAPHICS "" CACHE PATH "Directory containing generated packed_graphics.hpp")
  if(CPV_ORIGINAL_ICON)
    if(NOT EXISTS "\${CPV_ORIGINAL_ICON}")
      message(FATAL_ERROR "Original icon file does not exist")
    endif()
'''
# CMake expressions must remain literal.
old = old.replace("\\$", "$")
new = '''  # Both graphical payloads are permanent compressed C++ source arrays.
  set(CPV_ORIGINAL_ICON "\${CMAKE_CURRENT_BINARY_DIR}/embedded-app.ico")
  set(CPV_EMBEDDED_GRAPHICS "\${CMAKE_CURRENT_SOURCE_DIR}/src")
  add_executable(cpv_emit_app_icon src/emit_app_icon.cpp)
  target_link_libraries(cpv_emit_app_icon PRIVATE cpv_codec)
  add_custom_command(OUTPUT "\${CPV_ORIGINAL_ICON}"
    COMMAND $<TARGET_FILE:cpv_emit_app_icon> "\${CPV_ORIGINAL_ICON}"
    COMMAND "\${CMAKE_COMMAND}" -E touch "\${CMAKE_CURRENT_BINARY_DIR}/app_icon.rc"
    DEPENDS cpv_emit_app_icon src/packed_app_icon.hpp
    VERBATIM)
  add_custom_target(cpv_icon_resource DEPENDS "\${CPV_ORIGINAL_ICON}")
  add_dependencies(ClassicPhotoViewer cpv_icon_resource)
  if(CPV_ORIGINAL_ICON)
'''.replace("\\$", "$")
if s.count(old)!=1:
    raise RuntimeError("clean CMake anchor mismatch")
s=s.replace(old,new)
cm.write_text(s,encoding="utf-8")
readme=a.source/"README.md"
r=readme.read_text(encoding="utf-8")
r=r.replace("Build the clean source without captured Windows artwork:", "Build this self-contained local source snapshot (no external graphic files or asset store required):")
start=r.index("Optional locally generated candidate.ico")
end=r.index("\n\n## TIFF profile",start)
r=r[:start]+("The existing artwork is frozen in src/packed_graphics.hpp and src/packed_app_icon.hpp. "
             "The native build helper restores the ICO in the build directory; no source DLL, external asset file or runner store is required to build this tree. "
             "Artwork provenance remains the original Windows reference; these arrays are not claimed to be covered by the project MIT license. "
             "This snapshot is retained locally pending separate public redistribution clearance. HEVC patent/licensing considerations are separate.")+r[end:]
r=r.replace("This clean source tree excludes captured Windows artwork and test fixtures.","This local source tree contains the compressed graphics arrays and excludes test fixtures.")
readme.write_text(r,encoding="utf-8")
print(f"119/119 source resource bytes exact PASS; packed toolbar {len(data)} bytes, raw unique {size}")
print(f"ICO {len(ico)} bytes -> {len(encoded)} compressed bytes; SHA256 {hashlib.sha256(ico).hexdigest()}")
print("Self-contained C++ source arrays materialized; original appearance preserved byte-for-byte")
