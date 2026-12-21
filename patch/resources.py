"""Build the native installer's resource table without reading any game files."""
from hashlib import sha256
from pathlib import Path
from urllib.request import urlopen
from tarfile import open as tar_open
import re

from PIL import Image, ImageDraw

from artwork import HUD, TUTORIALS, ILLUSTRATIONS, PAD_MASKS, labels_for, symbol
from build_font import wrap_points, PUNCTUATION
from hd_graphics import changes
from prepare_text import ROOT, read_pairs, validate
from superres import MODEL, WORK

OUT = WORK / 'native'
VERSION = (ROOT.parent / 'VERSION').read_text().strip()


def source(repo, tag, digest):
    name = repo.split('/')[-1]
    archive = WORK / (name + '-src.tar.gz')
    if not archive.exists():
        with urlopen(f'https://codeload.github.com/{repo}/tar.gz/refs/tags/{tag}', timeout=120) as response:
            data = response.read()
        if sha256(data).hexdigest() != digest:
            raise ValueError(f'Unexpected {name} source archive')
        archive.write_bytes(data)
    folder = WORK / f'{name}-{tag}'
    if not (folder / 'CMakeLists.txt').is_file():
        if sha256(archive.read_bytes()).hexdigest() != digest:
            raise ValueError(f'Unexpected {name} source archive')
        with tar_open(archive) as tar:
            tar.extractall(WORK, filter='data')
    return folder


def installer_icon():
    image = Image.new('RGBA', (256, 256))
    pen = ImageDraw.Draw(image)
    pen.ellipse((9, 9, 247, 247), fill='#24796f')
    pen.ellipse((39, 153, 217, 331), fill='#aadcd1')
    for y in range(247, 256):
        pen.line((0, y, 255, y), fill=0)
    mask = Image.new('L', image.size)
    ImageDraw.Draw(mask).ellipse((9, 9, 247, 247), fill=255)
    image.putalpha(mask)
    pen.line((132, 170, 112, 104, 130, 70), '#ffffff', 10)
    pen.line((123, 134, 162, 112), '#ffffff', 9)
    for x,y,angle in [(130, 74, -41), (110, 108, 49), (160, 113, -58)]:
        leaf = Image.new('RGBA', (76, 76))
        ImageDraw.Draw(leaf).ellipse((24, 4, 52, 72), fill='white')
        image.alpha_composite(leaf.rotate(angle, Image.Resampling.BICUBIC), (x-38, y-38))
    image.save(OUT / 'setup.ico', sizes=[(s,s) for s in (16, 24, 32, 48, 64, 128, 256)])


def compile_resources():
    if not re.fullmatch(r'\d+\.\d+\.\d+', VERSION):
        raise ValueError('Invalid VERSION')
    OUT.mkdir(exist_ok=True, parents=True)
    ncnn = source('Tencent/ncnn', '20250503', '3afea4cf092ce97d06305b72c6affbcfb3530f536ae8e81a4f22007d82b729e9')
    ft = source('freetype/freetype', 'VER-2-14-1', '44bd69d1f0750603410cfd4f26f1c5523c5a3a087a2dfa8639b757dc7c6677be')
    (OUT / 'deps.cmake').write_text(f'set(NCNN_SRC "{ncnn.as_posix()}")\nset(FREETYPE_SRC "{ft.as_posix()}")\n', 'utf8')
    numeric = VERSION.replace('.', ',') + ',0'
    manifest = OUT / 'game.manifest'
    manifest.write_bytes((ROOT / manifest.name).read_text('utf8').encode())
    rc = [f'''#include <windows.h>
1 24 "{manifest.as_posix()}"
1 VERSIONINFO
FILEVERSION {numeric}
PRODUCTVERSION {numeric}
FILEOS 0x40004
FILETYPE 1
BEGIN
 BLOCK "StringFileInfo"
 BEGIN
  BLOCK "040904b0"
  BEGIN
   VALUE "FileDescription", "Eufloria HD Patch"
   VALUE "ProductName", "Eufloria HD Patch"
   VALUE "FileVersion", "{VERSION}"
   VALUE "ProductVersion", "{VERSION}"
   VALUE "OriginalFilename", "EufloriaHD-Patch.exe"
  END
 END
 BLOCK "VarFileInfo"
 BEGIN
  VALUE "Translation", 0x409, 1200
 END
END''']
    header = ['#pragma once', f'inline constexpr wchar_t version[] = L"{VERSION}";']

    def resource(index, path):
        rc.append(f'{index} RCDATA "{path.as_posix()}"')

    installer_icon()
    rc.append(f'10 ICON "{(OUT / "setup.ico").as_posix()}"')
    resource(101, WORK / 'sdl-build/SDL2.dll')
    resource(102, MODEL.with_suffix('.param'))
    resource(103, MODEL.with_suffix('.bin'))
    texts = read_pairs((ROOT / 'zh-CN.tsv').read_text('utf8').splitlines(), '\t')
    lines = []
    for key, text in texts.items():
        wrapped = wrap_points(text)
        validate(key, text, wrapped)
        if any(ord(c) in PUNCTUATION.values() for c in wrapped):
            raise ValueError(key)
        lines.append(key + '\t' + wrapped.translate(PUNCTUATION))
    table = '\n'.join(lines).encode()
    (OUT/'text.tsv').write_bytes(table)
    resource(104, OUT/'text.tsv')
    resource(105, WORK/'game.ttf')
    resource(106, WORK/'menu.ttf')
    resource(107, ROOT/'NotoSansSC-OFL.txt')
    header.append('inline constexpr wchar_t punctuation[] = L"' + ''.join(map(chr, PUNCTUATION)) + '";')
    header.append('struct Icon { const wchar_t *name; int id; };\ninline constexpr Icon icons[] = {')
    for i, name in enumerate(HUD + ['attributes', 'pan', 'zoom'], 201):
        if name in ('ok', 'sendall', 'help', 'send1', 'x1', 'doublespeed'):
            i = 0  # Render labels at the final resolution.
        else:
            file = OUT / f'{name}.png'
            symbol(name, 256).save(file)
            resource(i, file)
        header.append(f'    {{L"{name}", {i}}},')
    header.append(f'}};\ninline constexpr int hudCount = {len(HUD)};')
    for name, paths in [('tutorials', TUTORIALS), ('illustrations', ILLUSTRATIONS), ('masks', PAD_MASKS)]:
        header.append(f'inline constexpr const wchar_t *{name}[] = {{' + ','.join(f'L"{p}"' for p in paths) + '};')
    header.append('struct Label { const wchar_t *name; int l,t,r,b; const wchar_t *zh,*en; int px,fg,bg; };\ninline constexpr Label labels[] = {')
    for name in TUTORIALS:
        for l,t,r,b,zh,en,px,fg,bg in labels_for(name):
            header.append(f'    {{L"{name}",{l},{t},{r},{b},L"{zh}",L"{en}",{px},0x{fg[1:]},0x{bg[1:]}}},')
    header.append('};')
    header.append('struct Change { unsigned offset, size; const char *before,*after; };\ninline constexpr Change edits[] = {')
    def literal(data):
        return '"' + ''.join(f'\\x{b:02x}' for b in data) + '"'

    for offset, old, new in changes():
        if len(old) != len(new):
            raise ValueError(f'Inconsistent patch length at {offset:#x}')
        header.append(f'    {{{offset},{len(old)},{literal(old)},{literal(new)}}},')
    header.append('};')
    # Only rebuild the affected resource groups after an upgrade.
    for group, inputs in {
        'text': [OUT/'text.tsv', ROOT/'native/font.cpp', ROOT/'build_font.py', ROOT/'artwork.py', ROOT/'native/images.cpp'],
        'art': [ROOT/'artwork.py', ROOT/'native/images.cpp', ROOT/'native/font.cpp', MODEL.with_suffix('.bin'), MODEL.with_suffix('.param')],
        'ui': [ROOT/'artwork.py', ROOT/'native/images.cpp', ROOT/'native/font.cpp'],
        'game': [ROOT/'hd_graphics.py', manifest, WORK/'sdl-build/SDL2.dll'],
    }.items():
        stamp = sha256()
        if group != 'game':
            stamp.update((WORK/'game.ttf').read_bytes())
        for path in inputs:
            # Git line-ending preferences must not invalidate installed artwork.
            stamp.update(path.read_bytes() if path.suffix in ('.bin', '.dll') else path.read_text('utf8').encode())
        header.append(f'inline constexpr char {group}Revision[] = "{stamp.hexdigest()[:16]}";')
    (OUT/'payload.rc').write_text('\n'.join(rc)+'\n','utf8')
    (OUT/'generated.hpp').write_text('\n'.join(header)+'\n','utf8')


if __name__ == '__main__':
    compile_resources()
