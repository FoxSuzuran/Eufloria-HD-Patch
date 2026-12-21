"""Extract the pinned offline model at build time."""

from pathlib import Path

WORK = Path(__file__).resolve().parents[1] / ".work"
MODELS = WORK / "esr/models"
MODEL = MODELS / "realesr-animevideov3-x4"

if __name__ == "__main__":
    # The installer embeds the weights.
    import hashlib
    from urllib.request import urlopen
    from zipfile import ZipFile

    url = ("https://github.com/xinntao/Real-ESRGAN/releases/download/"
           "v0.2.5.0/realesrgan-ncnn-vulkan-20220424-windows.zip")
    archive = WORK / "realesrgan.zip"
    if not archive.exists():
        with urlopen(url, timeout=120) as response:
            data = response.read()
        if hashlib.sha256(data).hexdigest() != "abc02804e17982a3be33675e4d471e91ea374e65b70167abc09e31acb412802d":
            raise ValueError("超分模型下载包与指定版本不符")
        archive.write_bytes(data)
    MODELS.mkdir(parents=True, exist_ok=True)
    with ZipFile(archive) as z:
        for ext in (".bin", ".param"):
            target = MODEL.with_suffix(ext)
            target.write_bytes(z.read("models/" + target.name))
