#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
set -euo pipefail

if [[ $# != 2 || "$2" != *.html ]]; then
    echo "Usage: bash simulator/preview.sh INPUT.json OUTPUT.html" >&2
    exit 2
fi
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

python3 -B "$root/tools/ui_pack.py" -- "$1" "$work" >/dev/null
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror -I"$root/sdk" \
    "$root/simulator/preview.c" "$root/runtime/z8_ui_pack.c" \
    "$root/runtime/z8_present.c" -o "$work/preview"
"$work/preview" "$work"/UI??.ZUI > "$work/frames.json"
python3 -B - "$root/simulator/viewer.html" "$work/frames.json" "$2" <<'PY'
from pathlib import Path
import sys

template, capture, output = map(Path, sys.argv[1:])
output.parent.mkdir(parents=True, exist_ok=True)
output.write_text(template.read_text(encoding='utf-8').replace('__FRAMES__', capture.read_text(encoding='ascii')),
                  encoding='utf-8')
print(output)
PY
