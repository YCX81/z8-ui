#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
set -euo pipefail

if [[ $# != 2 || "$2" != *.html ]]; then
    echo "Usage: bash simulator/preview.sh INPUT.json|--demo OUTPUT.html" >&2
    exit 2
fi
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror -I"$root/sdk" \
    "$root/simulator/preview.c" "$root/runtime/z8_ui_pack.c" \
    "$root/runtime/z8_present.c" -o "$work/preview"

capture() {
    local source="$1" dir="$2"
    shift 2
    python3 -B "$root/tools/ui_pack.py" -- "$source" "$dir" >/dev/null
    "$work/preview" "$dir"/UI??.ZUI "$@" > "$dir.json"
}

if [[ $1 == --demo ]]; then
    for name in h22 slate; do
        capture "$root/plugins/$name/$name.json" "$work/$name" --demo
    done
else
    capture "$1" "$work/preview-pack"
fi

python3 -B - "$root/simulator" "$2" "$work"/*.json <<'PY'
import json
import sys
from pathlib import Path

src, output, *files = map(Path, sys.argv[1:])
data = [json.loads(f.read_text(encoding='ascii')) for f in files]
if len(data) == 1:
    data = data[0]
else:
    # All seven photo rows are static in the supplied designs.
    for pack in data:
        for frames in pack["photo"]:
            if frames.count(frames[0]) == len(frames):
                del frames[1:]
template = (src / "viewer.html").read_text(encoding="utf-8")
html = template.replace('__FRAMES__', json.dumps(data, separators=(',', ':')).replace('<', r'\u003c'))
html = html.replace('/*__VIEWER__*/', (src / "viewer.js").read_text(encoding="utf-8"))
output.parent.mkdir(parents=True, exist_ok=True)
output.write_text(html, encoding='utf-8')
print(output)
PY
