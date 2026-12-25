"""Rebuild CabinetBitmap.inc using the Unifont 16.0.04 .hex.gz distribution."""
import argparse
import gzip
from pathlib import Path
import xml.etree.ElementTree as ET

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("hex_gz", type=Path)
parser.add_argument("--ui-font", type=Path, help="NotoSansCJKsc-Regular.otf 2.004 from notofonts/noto-cjk (requires fonttools)")
args = parser.parse_args()
src = Path(__file__).resolve().parents[1] / "SpaceCadetPinball"
chars = set(range(32, 127))
for file in sorted((src / "Locales").glob("*.xml")):
    for entry in ET.parse(file).getroot():
        chars.update(ord(c) for c in (entry.text or "") if ord(c) >= 32)
for filename in ("FlightGuideText.inc", "FlightGuideText.h", "CabinetLocale.cpp", "CabinetMessages.inc", "GameMenu.cpp", "options.cpp", "winmain.cpp"):
    chars.update(ord(c) for c in (src / filename).read_text(encoding="utf-8-sig") if ord(c) >= 128)
chars -= {0xfeff}
glyphs = {}
with gzip.open(args.hex_gz, "rt", encoding="ascii") as hexfile:
    for line in hexfile:
        code, packed = line.strip().split(":")
        n = int(code, 16)
        if n not in chars:
            continue
        col = len(packed) // 16
        rows = [int(packed[i:i+col], 16) for i in range(0, len(packed), col)]
        glyphs[n] = "{0x%04x,%d,{%s}}," % (n, col*4, ",".join(hex(r) for r in rows))
if chars - glyphs.keys():
    raise ValueError(f"Missing code points: {sorted(chars - glyphs.keys())}")
(src / "CabinetBitmap.inc").write_text(
    "// GNU Unifont 16.0.04 subset. See ../Licenses/CabinetBitmap-OFL.txt.\n"
    + "\n".join(glyphs[n] for n in sorted(glyphs)) + "\n", encoding="ascii")
print(f"{len(glyphs)} glyphs")

if args.ui_font:
    from fontTools import subset
    from fontTools.ttLib import TTFont
    font = TTFont(args.ui_font, recalcTimestamp=False)
    needed = {n for n in chars if n >= 0x2e80}
    if needed - font.getBestCmap().keys():
        raise ValueError("Missing East Asian glyphs in the UI font")
    options = subset.Options()
    options.layout_features = []
    options.name_IDs = [0, 1, 2, 3, 4, 5, 6, 13, 14]
    selection = subset.Subsetter(options=options)
    selection.populate(unicodes=needed)
    selection.subset(font)
    for record in font["name"].names:
        names = {1:"Cabinet UI", 3:"CabinetUI-Regular-2.004", 4:"Cabinet UI Regular", 6:"CabinetUI-Regular"}
        if record.nameID in names:
            record.string = names[record.nameID].encode(record.getEncoding())
    cff = font["CFF "].cff
    cff.fontNames[0] = "CabinetUI-Regular"
    cff.topDictIndex[0].FullName = "Cabinet UI Regular"
    cff.topDictIndex[0].FamilyName = "Cabinet UI"
    target = src / "Fonts/CabinetUI.otf"
    target.parent.mkdir(exist_ok=True)
    font.save(target)
