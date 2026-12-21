"""Exercise installation, updates and recovery on temporary game copies."""

import os
import re
import struct
import subprocess
import tempfile
import sys
from time import monotonic
from pathlib import Path

from PIL import Image

from build_font import NAME, RECORD, blocks
from artwork import ILLUSTRATIONS, PAD_MASKS
from fixtures import BACKUP, ENGLISH, ENGLISH_HUD, EXE, SDL, STATUS, copy_files, find_game, managed
from prepare_text import MARKS, ROOT, translations, validate


def check_resources(game, scale):
    original, _ = translations(game / BACKUP)
    res = game / "res"
    rows = (res / "lang.csv").read_text("utf8").splitlines()
    assert rows[0] == "ID^Chinese^English" and rows[-1] == "Dummy^Dummy^Dummy"
    text = {}
    for line in rows[1:]:
        key, zh, en = line.split("^")
        assert key not in text and max(len(zh),len(en)) < 1024
        assert en.replace("\u2005 ", " ") == original["Previous" if key == "Prev" else key]
        text[key] = zh
    assert text.pop("Prev") == text["Previous"] and text.keys() == original.keys()
    parts = dict(blocks((res / f"{NAME}.fnt").read_bytes()))
    assert struct.unpack_from("<4H", parts[2]) == (32, 26, 2048, 1024)
    records = {r[0]: r for r in RECORD.iter_unpack(parts[4])}
    with Image.open(res / f"{NAME}_0.png") as atlas:
        assert atlas.size == (2048*scale, 1024*scale)
    for code, x, y, w, h, *_ in records.values():
        assert x+w <= 2048 and y+h <= 1024, code
    for key, value in text.items():
        validate(key, original[key], value.replace("{u57383}", "{u57347}"))
        assert value.count("{u57383}") == original[key].count("{u57347}"), key
        assert all(ord(c) in records and ord(c) < 0xe000 for c in MARKS.sub("", value + original[key])), key
        for icon in re.findall(r"\{u(\d+)\}", value):
            assert records[int(icon)][7] == 40, key
    for name in managed(game) + ENGLISH + ENGLISH_HUD:
        if name.suffix == ".png" and name.parent.name in ("Hud", "Tutorials"):
            size = 64 if name.parent.name == "Hud" else 512
            if name.relative_to("res").as_posix() in PAD_MASKS:
                size = 256
            with Image.open(game / name) as img:
                assert img.size == (size*scale, size*scale), name
    for name in ENGLISH + ENGLISH_HUD:
        assert (game / name).read_bytes() != (game / name.with_name(name.name[3:])).read_bytes()
    for name in ILLUSTRATIONS:
        with Image.open(res / name) as image, Image.open(game / BACKUP / "res" / name) as original:
            assert image.size == (original.width*scale, original.height*scale)
            assert image.getchannel("A").getextrema()[1] == 255 and image.convert("RGB").getbbox()
    exe = (game / EXE).read_bytes()
    assert b"PerMonitorV2" in exe and struct.unpack_from("<f", exe, 0x116378)[0] == 1.5/1024
    assert struct.unpack_from("<f", exe, 0x251A8)[0] == 98
    maximum = 32 - int(struct.unpack_from("<f", exe, 0x1167DC)[0])
    assert maximum == (192 if scale == 2 else 256)
    for offset in (0x45F55, 0xC3A70, 0x24630):
        capacity = struct.unpack_from("<I", exe, offset+1)[0] + 2
        assert capacity >= maximum + 2
    assert exe[0xD04A8] == exe[0xD04AE] == 4
    # Leave room after Help on the main and pause menus.
    for offset, help_id in ((0x88C51, 6), (0xA005C, 4)):
        assert exe[offset:offset+8] == bytes([0x83, 0xFE, help_id]) + bytes.fromhex("7503 0f58c0")
    library = (game / SDL).read_bytes()
    assert "Eufloria HD cursor and MSAA mod".encode("utf-16le") in library and b"../tex/" not in library
    assert all(label.encode("utf-16le") in library for label in (
        "Mod 选项", "Mod Options", "分辨率", "Display mode", "Quality", "Language", "Box selection"))
    print(f"{scale}x assets: 588 bilingual IDs + Prev, {len(records)} glyphs, HUD, artwork, world, options and DPI OK")


VERSION = (ROOT.parent / "VERSION").read_text().strip()
INSTALLER = ROOT.parent / "release/EufloriaHD-Patch.exe"


def run(game, mode, success=True):
    log = game / "install.log"
    start = monotonic()
    result = subprocess.run([INSTALLER, mode, "--game", game, "--log", log], timeout=600)
    assert result.returncode == (0 if success else 1), (result.returncode, log.read_text("utf8"))
    print(f"{mode}: {monotonic()-start:.2f}s {log.read_text('utf8')}", flush=True)


def smoke():
    # No game required. Simulate a process exit during the file replacement phase.
    with tempfile.TemporaryDirectory(prefix="Eufloria HD ") as tmp:
        game = Path(tmp)
        run(game, "install", False)
        (game / EXE).write_bytes(b"unsupported")
        run(game, "install", False)
        assert not (game / BACKUP).exists()
        work = game / ".eufloria-patch-work"
        (work / "before").mkdir(parents=True)
        (work / "owner").write_text("Eufloria HD 1.2.1.531 patch workspace\n", "ascii", newline="")
        (work / "before" / EXE).write_bytes(b"original")
        os.utime(work / "before" / EXE, (1700000000, 1700000000))
        (game / STATUS).write_text("partial", "ascii")
        (work / "pending").write_text(f"+ {EXE}\n- {STATUS}\n", "ascii", newline="")
        run(game, "recover")
        assert (game / EXE).read_bytes() == b"original" and not (game / STATUS).exists()
        assert (game / EXE).stat().st_mtime_ns == 1700000000000000000
        assert not work.exists()


def test_package():
    live = find_game()
    source = live / BACKUP if (live / BACKUP).is_dir() else live
    files = managed(source)
    with tempfile.TemporaryDirectory(prefix="Eufloria HD 测试 ") as tmp:
        game = Path(tmp)
        copy_files(source, game, files)
        extra = game / "res/Hud/hud_button_extra.png"
        extra.write_bytes(b"unrelated")
        prefs = game / "EufloriaHD.Patch.ini"
        saved = b"[Patch]\r\nEnglish=1\r\nQuality=2\r\n"
        prefs.write_bytes(saved)
        run(game, "install")
        check_resources(game, 4)
        status = game / STATUS
        assert status.read_text("utf8").startswith(f"Patch {VERSION}\n")
        unchanged = {f:(game/f).stat().st_mtime_ns for f in files + ENGLISH + ENGLISH_HUD}
        # A locked late target should roll earlier moves back, including their timestamps.
        with (game / SDL).open("rb"):
            run(game, "restore", False)
        assert not (game / ".eufloria-patch-work").exists()
        assert all((game/f).stat().st_mtime_ns == stamp for f,stamp in unchanged.items())
        run(game, "install")
        assert all((game/f).stat().st_mtime_ns == stamp for f,stamp in unchanged.items())
        # A UI-only release must reuse the original font and the expensive illustrations.
        status.write_text(status.read_text("utf8").replace("@ui ","@ui old-"), "utf8")
        run(game, "install")
        assert (game / "res/Hud/hud_button_ok.png").stat().st_mtime_ns != unchanged[Path("res/Hud/hud_button_ok.png")]
        assert all((game/f).stat().st_mtime_ns != unchanged[f] for f in ENGLISH_HUD)
        assert all((game/f).stat().st_mtime_ns == unchanged[f] for f in ENGLISH)
        run(game, "restore")
        assert extra.read_bytes() == b"unrelated" and prefs.read_bytes() == saved
        assert not status.exists() and not any((game / name).exists() for name in ENGLISH + ENGLISH_HUD)
        for name in files:
            assert (game / name).read_bytes() == (source / name).read_bytes(), name
        print(f"Restored all {len(files)} original files. Extra file and preferences unchanged.")


if __name__ == "__main__":
    smoke()
    if "--smoke" not in sys.argv:
        test_package()
