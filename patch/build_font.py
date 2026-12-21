"""Prepare line breaks and read BMFont blocks for tests."""

import re
import struct

NAME = "Myriad Pro Light"
RECORD = struct.Struct("<I4H3h2B")
# The engine treats U+E000 and above as icons. Remap full-width punctuation to unused slots.
PUNCTUATION = {ord(ch): 0x3400 + i for i, ch in enumerate("！（）＋，：？")}
ORIGINAL_CODE = {code: ch for ch, code in PUNCTUATION.items()}


def blocks(data):
    if data[:4] != b"BMF\x03":
        raise ValueError("需要原版 BMFont v3 字库")
    pos = 4
    while pos < len(data):
        tag, size = struct.unpack_from("<BI", data, pos)
        pos += 5
        yield tag, data[pos:pos + size]
        pos += size


def wrap_points(text):
    # ASCII spaces mark line breaks. Narrow spaces retain visible spacing.
    def segment(match):
        s = match[0]
        if not s.strip():
            return s
        tokens = re.findall(r"\{u\d+\}|Page (?:Up|Down)|[A-Za-z0-9./–]+|.", s)
        out = []
        count = 0
        for i, token in enumerate(tokens):
            prev = tokens[i - 1] if i else ""
            if (i and prev[-1] not in "（“《【• " and token[0] not in "），。？！、：；”》】… "
                    and len(tokens) > 10 and (count >= 3 or prev[-1] in "，。？！、：；…")):
                out.append(" ")
                count = 0
            out.append(token.replace(" ", "\u2005"))
            count += len(token)
        return "".join(out)

    return re.sub(r"[^~|#]+", segment, text)
