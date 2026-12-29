#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compile declarative UI descriptions into bounded, data-only ZUI packages."""
import argparse
import json
from pathlib import Path
import re
import struct
import zlib

PAGES = ("photo", "focus")
EVENTS = "up down left right ok cancel dial press drag release abort tap".split()
ACTIONS = "default consume activate back previous next move scroll prev_tab next_tab".split()
SOURCES = ["once", "rows", "parents"] + [f"tab{i}" for i in range(7)]
FLAGS = "selected disabled checked link value icon".split()
KEYS = "none label value icon title position tab_name tab_icon back arrow tick item return tab".split()
EASING = ["linear", "out_quad", "out_cubic"]


def require(ok, message):
    if not ok:
        raise ValueError(message)


def number(x, low, high):
    require(type(x) is int and low <= x <= high, f"expected {low}..{high}, got {x!r}")
    return x


def fields(obj, names):
    require(isinstance(obj, dict) and set(obj) <= set(names), f"unexpected fields in {obj!r}")


def encode_layer(page, layer):
    fields(layer, "source op key when box color size align step from track".split())
    src = SOURCES.index(layer.get("source", "once"))
    op = ["fill", "text", "icon", "hit"].index(layer["op"]) + 1
    key = KEYS.index(layer.get("key", "none"))
    require(key in [(0,), (1, 2, 4, 5, 6), (3, 7, 8, 9, 10), (11, 12, 13)][op - 1], "wrong resource")
    require(key not in (1, 2, 3) or src in (1, 2), "row resource outside row")
    require(key != 11 or src == 1, "item requires rows")
    require(key != 13 or src >= 3, "tab target requires a tab")
    yes = no = 0
    for flag in layer.get("when", []):
        if flag.startswith("!"):
            no |= 1 << FLAGS.index(flag[1:])
        else:
            yes |= 1 << FLAGS.index(flag)
    require(not yes & no, "contradictory conditions")
    color = layer.get("color", "#000000")
    require(re.fullmatch("#[a-fA-F0-9]{6}", color), "invalid RGB")
    size = number(layer.get("size", 0), 0, 96)
    require(op != 2 or 8 <= size <= 64, "invalid text size")
    align = ["left", "center", "right"].index(layer.get("align", "left"))
    x, y, w, h = layer["box"]
    dx, dy = layer.get("from", [0, 0])
    sx, sy = layer.get("step", [0, 0])
    tx, tw = layer.get("track", [0, 0])
    coords = [number(i, -720, 720) for i in (x, y, w, h, dx, dy, sx, sy)]
    number(tx, 0, 255)
    number(tw, 0, 255)
    require(w > 0 and h > 0 and (not (tx or tw) or src == 0), "invalid box or track")
    last = (2 if page == 1 and src == 1 else 6) if src in (1, 2) else 0
    for i in (0, last):
        for t in (0, 1):
            a, b = x + i*sx + t*dx, y + i*sy + t*dy
            require(0 <= a <= 720-w-tx-tw and 0 <= b <= 480-h, f"outside canvas {layer}")
    return struct.pack("<8B8hIBB2x", page, src, op, key, yes, no, size, align,
                       *coords, int(color[1:], 16), tx, tw)


def compile_ui(spec):
    fields(spec, ("id", "name", "duration_ms", "easing", "pages"))
    slot = number(spec["id"], 1, 32)
    require(slot not in (2, 3), "reserved slot")
    name = spec["name"]
    require(re.fullmatch(r"[A-Za-z0-9_ .\u3040-\u30ff\u4e00-\u9fff-]{1,18}", name) and name.strip() == name and
            all(ord(c) < 65536 for c in name), "invalid name")
    ms = number(spec.get("duration_ms", 0), 0, 2000)
    curve = EASING.index(spec.get("easing", "linear"))
    fields(spec["pages"], PAGES)
    front = bytearray(2)
    events = bytearray(24)
    body = bytearray()
    mask = 0
    for i, key in enumerate(PAGES):
        if key not in spec["pages"]:
            continue
        mask |= 1 << i
        view = spec["pages"][key]
        fields(view, ("events", "layers"))
        bindings = view.get("events", {})
        fields(bindings, EVENTS + ["rear_dial", "front_dial"])
        require(not ("dial" in bindings and "rear_dial" in bindings), "duplicate rear dial")
        for event, action in bindings.items():
            if event == "front_dial":
                front[i] = ACTIONS.index(action)
                continue
            if event == "rear_dial":
                event = "dial"
            events[12*i + EVENTS.index(event)] = ACTIONS.index(action)
        require(any(layer["op"] != "hit" for layer in view["layers"]), "empty page")
        for layer in view["layers"]:
            body.extend(encode_layer(i, layer))
    require(mask and len(body) <= 128*32, "expected 1..128 layers")
    data = bytearray(struct.pack("<4s4BHH4x40s24s", b"ZUIP", 1, slot, curve, mask, ms,
                                 len(body)//32, name.encode("utf-16le"), events)) + body
    if any(front):
        data[4] = 2
        data[54:56] = front
    struct.pack_into("<I", data, 12, zlib.crc32(data))
    return bytes(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("description", type=Path)
    parser.add_argument("output", type=Path, help="Output directory for UIxx.ZUI")
    args = parser.parse_args()
    try:
        data = compile_ui(json.loads(args.description.read_text(encoding="utf-8")))
    except (TypeError, KeyError, ValueError, AttributeError) as error:
        parser.error(str(error))
    args.output.mkdir(parents=True, exist_ok=True)
    path = args.output / f"UI{data[5]:02}.ZUI"
    path.write_bytes(data)
    print(path, len(data))


if __name__ == "__main__":
    main()
