import re
import sys
import unittest

from prepare_text import ROOT, read_pairs, validate
from build_font import PUNCTUATION, wrap_points


class TranslationTests(unittest.TestCase):
    def test_scope(self):
        translations = read_pairs((ROOT / "zh-CN.tsv").read_text("utf-8").splitlines(), "\t")
        self.assertEqual(len(translations), 588)
        self.assertEqual(translations["01_01"], "na")
        self.assertEqual(translations["Dummy"], "Dummy")
        self.assertEqual(translations["Previous"], "上一页")
        self.assertEqual(sum(len(re.findall(r"\{u\d+\}", v)) for v in translations.values()), 125)
        for key, text in translations.items():
            wrapped = wrap_points(text)
            validate(key, text, wrapped)
            self.assertTrue(all(ord(ch) < 0xe000 for ch in wrapped.translate(PUNCTUATION)), key)

    def test_wrapping(self):
        text = "看，按{u57375}移动视野，或按 Page Down 缩小。"
        wrapped = wrap_points(text)
        self.assertIn("Page\u2005Down", wrapped)
        self.assertIn("{u57375}", wrapped)
        self.assertNotRegex(wrapped, r" [。，？！、：）”]")
        self.assertEqual(wrapped.replace(" ", "").replace("\u2005", " "), text)

    def test_duplicate(self):
        with self.assertRaises(ValueError):
            read_pairs(["Play\t开始", "Play\t其他"], "\t")

    def test_controls(self):
        source = "Hello|Press {u57374}~ ~Next##Last"
        good = "你好|按 {u57374}~ ~下一条##最后"
        validate("test", source, good)
        for old, new in (("~ ~", "~~"), ("##", "#"), ("|", "~"),
                         ("57374", "57373"), ("你", "^"), ("按", "{x}"), ("按", "\ue001")):
            with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                validate("test", source, good.replace(old, new))


if __name__ == "__main__":
    unittest.main(testRunner=unittest.TextTestRunner(stream=sys.stdout))
