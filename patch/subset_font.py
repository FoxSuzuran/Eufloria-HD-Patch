"""Build the game's variable font and a small static face for Windows menus."""

from hashlib import sha256
from urllib.request import urlopen

from fontTools import subset
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont

from prepare_text import ROOT

WORK = ROOT.parent / ".work"
SOURCE = WORK / "noto-2.004.ttf"
URL = ("https://raw.githubusercontent.com/notofonts/noto-cjk/"
       "523d033d6cb47f4a80c58a35753646f5c3608a78/Sans/Variable/TTF/Subset/NotoSansSC-VF.ttf")


def build(name, sources, *, menu=False):
    font = TTFont(SOURCE, recalcTimestamp=False)
    chars = set(range(32, 127))
    for path in sources:
        chars.update(ord(c) for c in path.read_text("utf8") if ord(c) >= 128)
    missing = chars.difference(font.getBestCmap())
    if missing:
        raise ValueError(f"Missing glyphs in {name}: {''.join(map(chr, sorted(missing)))}")
    options = subset.Options()
    options.layout_features = []
    subsetter = subset.Subsetter(options)
    subsetter.populate(unicodes=chars)
    subsetter.subset(font)
    if menu:
        instantiateVariableFont(font, {"wght": 400}, inplace=True)
        names = {1: "Eufloria SC", 2: "Regular", 3: "Eufloria SC Regular", 4: "Eufloria SC", 6: "EufloriaSC"}
        for key in (*names, 16, 17):
            font["name"].removeNames(nameID=key)
        for key, value in names.items():
            font["name"].setName(value, key, 3, 1, 0x409)
    font.save(WORK / name)


if __name__ == "__main__":
    WORK.mkdir(exist_ok=True)
    if not SOURCE.exists():
        with urlopen(URL, timeout=120) as response:
            data = response.read()
        if sha256(data).hexdigest() != "d68bafcb48a2707749396aa12bbbd833cb70401f3a9a689fd2902c7e0d295964":
            raise ValueError("Unexpected Noto Sans SC font")
        SOURCE.write_bytes(data)
    native = ROOT / "native"
    build("game.ttf", [ROOT / "zh-CN.tsv", ROOT / "artwork.py", ROOT / "build_font.py", native / "images.cpp"])
    build("menu.ttf", [ROOT / "cursor/options.h", *native.glob("*.cpp"), *native.glob("*.hpp")], menu=True)
