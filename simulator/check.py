# SPDX-License-Identifier: GPL-3.0-only
"""Check the numeric capture embedded in a generated offline preview."""
import json
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]


def preview(source, output):
    subprocess.run(["bash", root/"simulator/preview.sh", source, output], check=True,
                   stdout=subprocess.DEVNULL)
    page = output.read_text(encoding="utf-8")
    return json.loads(page.split('type="application/json">')[1].split("</script>")[0])


with tempfile.TemporaryDirectory() as tmp:
    output = Path(tmp)/"preview page.html"
    for name in ("h22", "slate"):
        capture = preview(root/"plugins"/name/(name+".json"), output)
        assert "".join(map(chr, capture["name"])).lower() == name
        for key, count in (("photo", 7), ("focus", 3)):
            rows = capture[key]
            assert len(rows) == count and rows[0][-1] != rows[1][-1]
            for frames in rows:
                assert len(frames) == 21
                for frame in frames:
                    assert frame["commands"]
                    for _, x, y, w, h, *_ in frame["commands"] + frame["hits"]:
                        assert 0 <= x < x+w <= 720 and 0 <= y < y+h <= 480
        assert capture["focus"][0][0] != capture["focus"][0][-1]

    source = Path(tmp)/"single page.json"
    source.write_text(json.dumps({
        "id": 8, "name": "测试", "pages": {"focus": {"layers": [
            {"op": "fill", "box": [6, 9, 270, 100], "color": "#123456"}
        ]}}
    }), encoding="utf-8")
    capture = preview(source, output)
    assert "photo" not in capture and capture["duration"] == 0
    assert capture["name"] == list(map(ord, "测试"))
    assert capture["focus"][1] == [{"commands": [[1,6,9,270,100,0x123456,0,0,0]], "hits": []}]

print("Offline preview: H22, Slate and single-page layout OK")
