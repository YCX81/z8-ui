# z8-ui

**[Live Demo](https://ycx81.github.io/z8-ui/)** · Switch between H22 and Slate, open Focus mode and replay the transition in slow motion. Try the arrow keys, Enter and Esc or tap the screen.

**English** · [简体中文](README.zh-CN.md) · [Backend API](docs/ui-backend.md) · [LVGL port](lvgl/openvg/README.md) · [Firmware host](https://github.com/YCX81/z8-extended/tree/feat/ui-framework)

Build and preview custom Nikon Z8 menus on a computer. The SDK includes a C11 presentation runtime, input routing, independent LCD and EVF settings, a data-only card package format and example plugins. A desktop preview needs Python 3 and a C compiler. The test suite uses Bash and Clang with ASan and UBSan.

## Try a design

```sh
git clone https://github.com/YCX81/z8-ui.git
cd z8-ui
bash simulator/preview.sh plugins/h22/h22.json dist/h22.html
bash simulator/preview.sh plugins/slate/slate.json dist/slate.html
python3 -B tools/ui_pack.py plugins/h22/h22.json dist/FWEXT
python3 -B tools/ui_pack.py plugins/slate/slate.json dist/FWEXT
bash tests/check.sh
```

Open the HTML files offline. Select a row, inspect hit regions and replay the focus menu transition. The [viewer](simulator/README.md) samples the C runtime using synthetic menu data. Fonts and icons are approximations.

| Design | Source | Output |
| --- | --- | --- |
| H22 | [Card description](plugins/h22/h22.json) | `UI01.ZUI` |
| Slate | [Card description](plugins/slate/slate.json) and [C reference](plugins/slate/z8_slate.c) | `UI04.ZUI` |
| Extensions row | [C plugin](plugins/extensions/z8_extensions.c) | Linked with the host |
| Focus crosshair | [C plugin](plugins/crosshair/z8_crosshair.c) | Linked with the host |

The samples cover the landscape photo and focus menus. A host with ZUIP support must already be installed to load packages. Stock firmware and default builds do not install these files. Packages contain data only. The host retains camera settings, handles unsupported pages and falls back to the stock UI.

## Develop a backend

Start with [the marker](examples/marker.c) and run `bash tools/check_backend.sh`. Only [SDK headers](sdk) are needed to compile a backend. [The owner contract](docs/ui-backend.md) separates timer and layout updates from synchronous OpenVG painting. A Draw Unit can call VG directly.

The [LVGL 9.6.1 port](lvgl/openvg/README.md) and [custom animation engine](animation/README.md) are planned work. Both can use the same host. The [runtime](runtime) already handles page transitions, controls, package validation, routing and persistence. The C interface is a source-level contract. Rebuild it with the matching host.

## Test with z8-extended

The firmware project pins this repository at `ui` on [feat/ui-framework](https://github.com/YCX81/z8-extended/tree/feat/ui-framework). From this checkout, set the development override for a local integration test.

```sh
export Z8_UI_ROOT="$PWD"
git clone -b feat/ui-framework https://github.com/YCX81/z8-extended.git ../z8-extended
cd ../z8-extended
bash tests/ui/paint.sh
bash tests/ui/menu.sh check
```

The [integration guide](https://github.com/YCX81/z8-extended/blob/feat/ui-framework/docs/ui-integration.md) covers the pinned checkout. Native GUI objects, OpenVG binding, clock hardware, controller tables and firmware hooks stay there. Coordinate changes in [issue #11](https://github.com/YCX81/z8-extended/issues/11).

## Source and license

Portable sources were split from [z8-extended at 14de8b5](https://github.com/YCX81/z8-extended/tree/14de8b5495735d9058f72aba260f9f11a5f4d3ba). The H22 example is a declarative adaptation of the contributed design. Original camera resources and firmware are excluded. See [GPL-3.0-only](LICENSE).
