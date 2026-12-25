"""Download the two open-licensed (OFL) fonts from npm and unpack them into build/."""
import io, json, tarfile, urllib.request
from pathlib import Path
from fontTools.ttLib import TTFont

BUILD = Path(__file__).resolve().parent.parent / "build"
FONTS = {"jetbrains-mono": "jetbrains-mono-latin-500-normal", "cormorant-garamond": "cormorant-garamond-latin-500-italic"}


def get(url):
    with urllib.request.urlopen(url, timeout=60) as r:
        return r.read()


BUILD.mkdir(exist_ok=True)
for pkg, name in FONTS.items():
    out = BUILD / f"{name}.ttf"
    if out.exists():
        continue
    meta = json.loads(get(f"https://registry.npmjs.org/@fontsource/{pkg}/latest"))
    with tarfile.open(fileobj=io.BytesIO(get(meta["dist"]["tarball"]))) as t:
        f = TTFont(io.BytesIO(t.extractfile(f"package/files/{name}.woff").read()))
    f.flavor = None
    f.save(out)
    print("font ready:", name)
