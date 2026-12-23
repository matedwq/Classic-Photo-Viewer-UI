"""Export lean production trees from the Git root into a new directory."""
import argparse
from pathlib import Path
import re
import shutil
import zipfile

profiles = ('windows-x64', 'windows-arm64', 'macos-arm64')


def export(profile, dest):
    root = dest / ('ClassicPhotoViewer-0.7.7-' + profile)
    root.mkdir(parents=True)
    mac = profile == 'macos-arm64'
    arch = 'amd64' if profile.endswith('x64') else 'arm64'
    build = Path('CMakeLists.txt').read_text(encoding='utf-8').split('option(CPV_BUILD_TESTS')[0]
    if mac:
        build = (build[:build.index('# Installer/updater')] +
                 build[build.index('add_library(cpv_codec STATIC'):build.index('# Build tools and tests')] +
                 build[build.index('# Standalone, offline'):])
        sources = build.split('# Standalone, offline')[0] + ' src/diagnostic.cpp src/ui_vector.cpp src/app_icon.cpp'
    else:
        # Remove the optional developer-only Win32 icon test block.
        start = build.index('    if(EXISTS "', build.index('Missing toolbar shapes'))
        end = build.index('    if(MSVC)\n      target_compile_options(ClassicPhotoViewer PRIVATE /Gy', start)
        build = build[:start] + build[end:]
        sources = build + ' src/toolbar_shapes.hpp'
    files = {Path(x) for x in re.findall(r'\b(?:tools|src)/[\w./-]+\.(?:cpp|hpp|rc\.in|rc|in)\b', sources)}
    files.update(Path('src/arch', arch).glob('*'))
    files.update(Path('ports', profile).glob('*'))
    files.update(map(Path, ['LICENSE', 'THIRD_PARTY_NOTICES.txt', 'src/version.hpp.in']))
    copied = set()
    while files:
        p = files.pop()
        if p in copied or ('arch' in p.parts and arch not in p.parts):
            continue
        if not p.is_file():
            raise RuntimeError('Missing source: ' + str(p))
        copied.add(p)
        target = root / p
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(p, target)
        for name in re.findall(r'^\s*#\s*include\s*"([^"]+)"', p.read_text(encoding='utf-8'), re.M):
            for base in (p.parent, Path('src')):
                local = base / name
                if local.is_file():
                    files.add(local.resolve().relative_to(Path.cwd()))
                    break
    (root / 'CMakeLists.txt').write_text(build, encoding='utf-8')
    if mac:
        command = ('cmake -S . -B build -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_BUILD_TYPE=Release\n'
                   'cmake --build build --parallel 4 --target ClassicPhotoViewer')
    else:
        command = ('cmake -S . -B build -T v143 -A ' + ('x64' if arch == 'amd64' else 'ARM64') +
                   '\ncmake --build build --config Release --parallel 2 --target ClassicPhotoViewerSetup ClassicPhotoDiagnostic')
    (root / 'BUILD.md').write_text('# Classic Photo Viewer UI 0.7.7 · ' + profile + '\n\n    ' +
                                   command.replace('\n','\n    ') + '\n', encoding='utf-8')
    with zipfile.ZipFile(str(root) + '-source.zip', 'x', zipfile.ZIP_DEFLATED) as package:
        for p in sorted(root.rglob('*')):
            if p.is_file():
                package.write(p, p.relative_to(dest))
    print(profile, len(copied), 'production sources and license files')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('dest', type=Path)
    parser.add_argument('--target', choices=profiles)
    args = parser.parse_args()
    for profile in ([args.target] if args.target else profiles):
        export(profile, args.dest)
