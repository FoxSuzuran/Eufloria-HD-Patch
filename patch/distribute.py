"""Smoke-test the Windows binary and package the explicit release allowlist."""
from pathlib import Path
import re
from shutil import copyfile, which
import subprocess
from zipfile import ZIP_DEFLATED, ZipFile

from resources import ROOT, WORK, OUT, VERSION

RELEASE = ROOT.parent / 'release'
EXE = 'EufloriaHD-Patch.exe'


def package():
    exe = OUT / EXE
    subprocess.run([exe, 'self-test'], check=True, timeout=60)
    toolchain = Path(which('x86_64-w64-mingw32-clang++')).parents[1]
    deps = subprocess.check_output([toolchain / 'bin/llvm-objdump.exe', '-p', exe], text=True)
    imports = set(re.findall(r'DLL Name: (\S+)', deps.lower(), re.I))
    system = set('advapi32 bcrypt comctl32 comdlg32 d2d1 dwrite gdi32 kernel32 msvcrt ole32 oleaut32 shell32 user32 windowscodecs'.split())
    unexpected = imports - {name + '.dll' for name in system}
    if not imports or unexpected:
        raise RuntimeError(f'Check installer dependencies: {unexpected or imports}')
    notices = [
        ('SDL 2.0.12 (modified for Eufloria HD menus, language, input and MSAA)',
         WORK / 'SDL2-2.0.12/COPYING.txt'),
        ('Real-ESRGAN / realesr-animevideov3', ROOT / 'Real-ESRGAN-LICENSE.txt'),
        ('ncnn 20250503', WORK / 'ncnn-20250503/LICENSE.txt'),
        ('Noto Sans SC (game and menu subsets)', ROOT / 'NotoSansSC-OFL.txt'),
        ('Portions of this software are copyright © 2025 The FreeType Project (www.freetype.org). All rights reserved.',
         WORK / 'freetype-VER-2-14-1/docs/FTL.TXT'),
        ('LLVM-MinGW runtime', toolchain / 'LICENSE.TXT'),
    ]
    RELEASE.mkdir(exist_ok=True)
    notice = RELEASE / 'ThirdPartyNotices.txt'
    notice.write_text('\n\n'.join(f'{name}\n\n{path.read_text("utf8", errors="replace")}'
                                 for name, path in notices), encoding='utf-8-sig')
    instructions = RELEASE / '使用说明.txt'
    instructions.write_text((ROOT / instructions.name).read_text('utf8').replace('{version}', VERSION), 'utf-8-sig')
    changelog = ROOT.parent / 'CHANGELOG.md'
    entry = changelog.read_text('utf8').split('\n## ', 2)[1]
    title, notes = entry.split('\n', 1)
    if title.split()[0] != VERSION or not notes.strip():
        raise ValueError('The first CHANGELOG entry must match VERSION')
    (WORK / 'release-notes.md').write_text(notes.strip() + '\n', 'utf8')
    copyfile(exe, RELEASE / EXE)
    archive = RELEASE / f'EufloriaHD-Patch-{VERSION}.zip'
    with ZipFile(archive, 'w', ZIP_DEFLATED) as output:
        for path in (RELEASE / EXE, instructions, notice, ROOT.parent / 'LICENSE', changelog):
            output.write(path, path.name)
    print(f'{archive} ({archive.stat().st_size/2**20:.2f} MiB), EXE {exe.stat().st_size/2**20:.2f} MiB')


if __name__ == '__main__':
    package()
