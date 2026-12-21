"""Prepare private Steam fixtures for the native installer tests."""
import os
from pathlib import Path
import re
import shutil
import winreg

from artwork import HUD, ILLUSTRATIONS, LABELED, PAD_MASKS, TUTORIALS

GAME = Path(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)")) / "Steam/steamapps/common/Eufloria HD"
EXE = "EufloriaHD.exe"
BACKUP = "EufloriaHD.Patch.backup"
STATUS = "EufloriaHD.Patch.txt"
SDL = Path("SDL2.dll")
ENGLISH = [Path(f"res/Tutorials/EN_Mouse_{name}.png") for name in LABELED]
ENGLISH_HUD = [Path(f"res/Hud/EN_hud_button_{name}.png") for name in ("ok", "sendall")]


def find_game():
    roots = [GAME, Path.cwd()]
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, r"Software\Valve\Steam") as key:
            steam = Path(winreg.QueryValueEx(key, "SteamPath")[0])
        libraries = (steam / "steamapps/libraryfolders.vdf").read_text("utf8")
        for path in re.findall(r'"path"\s+"([^"]+)"', libraries):
            roots.append(Path(path) / "steamapps/common/Eufloria HD")
    except OSError:
        pass
    return next((p for p in roots if (p / EXE).is_file()), GAME)


def managed(root):
    files = [Path(EXE), Path("res/lang.csv"), Path("res/Myriad Pro Light.fnt"),
             Path("res/Myriad Pro Light_0.png"), Path("res/EufloriaTitle.png")]
    files.extend(Path(f"res/Hud/hud_button_{name}.png") for name in HUD)
    files.extend(Path(f"res/Tutorials/Mouse_{name}.png") for name in TUTORIALS)
    files.extend(Path("res") / name for name in (*ILLUSTRATIONS, *PAD_MASKS))
    files.append(SDL)
    if any(not (root / p).is_file() or not (root / p).resolve().is_relative_to(root) for p in files):
        raise ValueError("游戏资源不完整，或文件指向游戏目录以外。")
    return files


def copy_files(source, dest, files):
    for name in files:
        target = dest / name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source / name, target)
