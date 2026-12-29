#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Standalone CPU tests. No camera, firmware or external UI library is needed.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT
export PYTHONDONTWRITEBYTECODE=1
export CC="${CC:-clang}"

python3 -B -m unittest discover -s tests -v

flags=(-std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -O1 -g
       -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -Isdk)
build_test() {
    local name="$1"
    shift
    "$CC" "${flags[@]}" "tests/ui/test_$name.c" "$@" -o "$out/$name"
}

ui=(runtime/z8_present.c runtime/z8_output.c runtime/z8_registry.c)
slate=(-Iplugins/slate plugins/slate/z8_slate.c)
build_test output "${ui[@]}"
"$out/output"
build_test registry "${ui[@]}" runtime/z8_focus.c \
    -Iplugins/crosshair plugins/crosshair/z8_crosshair.c \
    -Iplugins/extensions plugins/extensions/z8_extensions.c
"$out/registry"
build_test focus_plugin "${ui[@]}" runtime/z8_focus.c
"$out/focus_plugin"
build_test plugin_settings runtime/z8_plugin_settings.c
"$out/plugin_settings"
build_test slate "${ui[@]}" "${slate[@]}"
"$out/slate"

python3 -B tools/ui_pack.py plugins/h22/h22.json "$out/FWEXT"
python3 -B tools/ui_pack.py plugins/slate/slate.json "$out/FWEXT"
build_test ui_pack runtime/z8_present.c runtime/z8_ui_pack.c "${slate[@]}"
"$out/ui_pack" "$out/FWEXT/UI04.ZUI" "$out/FWEXT/UI01.ZUI"

# This process loads both designs from the card. Never link a plugin here.
build_test pack_boot "${ui[@]}" runtime/z8_controls.c runtime/z8_ui_pack.c \
    runtime/z8_plugin_store.c runtime/z8_plugin_settings.c
python3 -B tests/ui/pack_boot.py "$out/pack_boot"

python3 -B simulator/check.py
bash "$ROOT/tools/check_backend.sh"
