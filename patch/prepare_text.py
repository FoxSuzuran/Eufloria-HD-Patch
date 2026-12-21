"""Validate translated strings against the original language table."""

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent
MARKS = re.compile(r"[~|#]|\{u[0-9]+\}")


def read_pairs(rows, separator):
    pairs = {}
    for row in rows:
        key, value = row.split(separator)
        if not key or not value or key in pairs:
            raise ValueError(f"空字段或重复 ID {key!r}")
        pairs[key] = value
    return pairs


def validate(key, source, text):
    if any(c in MARKS.sub("", text) for c in "{}^\t\r\n\0"):
        raise ValueError(f"{key} 含无效标记或分隔符")
    if MARKS.findall(source) != MARKS.findall(text):
        raise ValueError(f"{key} 的分段、换行或图标顺序有误")
    # Blank segments in 01_INTRO control timing.
    def blanks(s):
        return [part if not part.strip() else None for part in re.split(r"[~|]", s)]

    if blanks(source) != blanks(text):
        raise ValueError(f"{key} 的空白分段发生变化")
    if any(ord(c) > 0xFFFF or 0xE000 <= ord(c) <= 0xF8FF or ord(c) < 32 for c in text):
        raise ValueError(f"{key} 含未支持的字符或裸图标")


def translations(game):
    data = (game / "res" / "lang.csv").read_bytes()
    header, *rows = data.decode("utf-8").split("\r\n")
    if header != "ID^English":
        raise ValueError("需要 Steam 版英文语言表")
    source = read_pairs(rows, "^")
    translated = read_pairs((ROOT / "zh-CN.tsv").read_text("utf-8").splitlines(), "\t")
    if translated.keys() != source.keys():
        raise ValueError(f"语言表 ID 不一致：{translated.keys() ^ source.keys()}")
    for key, text in translated.items():
        validate(key, source[key], text)
    return source, {key: translated[key] for key in source}
