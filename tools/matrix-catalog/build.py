"""Build a standalone font specimen from the game's verification export."""
import argparse
import base64
import hashlib
import json
from pathlib import Path
import re


HERE = Path(__file__).resolve().parent
SOURCE = HERE.parents[1] / "SpaceCadetPinball"


def cabinet_strings():
    source = (SOURCE / "translations.cpp").read_text(encoding="utf-8-sig")
    blocks = re.split(r"\bMsg::(\w+),\s*\{\s*(?=\{\s*Lang::)", source)
    entries = []
    for key, block in zip(blocks[1::2], blocks[2::2]):
        number = int(key[6:]) if key.startswith("STRING") else 0
        if not (101 <= number <= 136 or 145 <= number <= 201 or 205 <= number <= 256
                or 272 <= number <= 277 or 280 <= number <= 288 or key == "ControlJackpotDoubled"):
            continue
        languages = {lang: json.loads(value) for lang, value in
                     re.findall(r'Lang::(English|Russian),\s*("(?:[^"\\]|\\.)*")', block)}
        group = "table"
        if 123 <= number <= 136 or 196 <= number <= 201 or number in (151, 272):
            group = "game"
        elif 184 <= number <= 193 or number in (273, 274):
            group = "rank"
        elif 161 <= number <= 180 or 205 <= number <= 256 or number in (275, 276):
            group = "mission"
        elif number == 277 or 280 <= number <= 288:
            group = "score"
        entries.append(dict(id=number or key, group=group, ru=languages["Russian"], en=languages["English"]))
    gameplay = "\n".join((SOURCE / n).read_text(encoding="utf-8-sig")
                         for n in ("control.cpp", "pb.cpp", "TPinballTable.cpp"))
    referenced = set(re.findall(r"Msg::(STRING\d+|ControlJackpotDoubled)\b", gameplay))
    keys = {"STRING"+str(r["id"]) if isinstance(r["id"], int) else r["id"] for r in entries}
    assert not referenced - keys, referenced - keys
    assert len(entries) == len(keys)
    return entries


def read_export(folder):
    maps = {"ru": {}, "en": {}}
    lens = None
    for line in (folder / "matrix.txt").read_text("ascii").splitlines():
        kind, *data = line.split()
        if kind == "g":
            russian, code, width, *sites = map(int, data)
            maps["ru" if russian else "en"][chr(code)] = [width, sites]
        elif kind == "l":
            texels, size, inset = map(int, data[:3])
            rgba = bytes.fromhex(data[3])
            assert len(rgba) == 4 * size * size
            lens = dict(texels=texels, size=size, inset=inset, pixels=base64.b64encode(rgba).decode())
    dims = re.search(r"Panel dimensions: (\d+) (\d+) (\d+) (\d+)", (folder / "report.txt").read_text())
    assert dims and lens and all(maps.values())
    return dict(font=maps, lens=lens,
                dims=list(map(int, dims.groups())), entries=cabinet_strings())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("export", type=Path, help="verification directory made with SPACECADET_EXPORT_MATRIX=1")
    cli.add_argument("output", type=Path)
    args = cli.parse_args()
    data = read_export(args.export)
    hyphens = (SOURCE / "CabinetHyphens.h").read_text(encoding="utf-8-sig")
    data["hyphens"] = re.findall(r'U"([а-яё|]+)"', hyphens)
    assert data["hyphens"]
    payload = json.dumps(data, ensure_ascii=False, separators=(",", ":")).replace("<", "\\u003c")
    html = (HERE / "template.html").read_text(encoding="utf8").replace("/* MATRIX_DATA */", payload)
    args.output.write_text(html, encoding="utf8")
    print(f"{len(data['entries'])} bilingual resources; "
          f"SHA-256 {hashlib.sha256(args.output.read_bytes()).hexdigest()}")
