# Interactive menu preview

[Live Demo](https://ycx81.github.io/z8-ui/) · [H22](https://ycx81.github.io/z8-ui/?theme=h22) · [Slate](https://ycx81.github.io/z8-ui/?theme=slate)

Build the same self-contained page locally with `bash simulator/preview.sh --demo dist/site/index.html`. The [Pages workflow](../.github/workflows/pages.yml) builds and checks both packs on each push to main. Only the generated site is published.

Switch designs at any time. Tap **Focus mode** or press Enter on the highlighted row. Use ↑ and ↓ to move the highlight, Enter to confirm or Esc to cancel. Tap a mode to confirm it directly. Other photo settings cycle through sample values. Only Photo and Focus mode are available. Drag the timeline or replay the focus transition at a slower speed. The demo keeps selections in memory until you reset or reload.

## Preview a single pack

Run these commands from the repository root with Bash, Python 3 and a C11 compiler. Set `CC=clang` to select Clang.

```sh
bash simulator/preview.sh plugins/h22/h22.json dist/h22.html
bash simulator/preview.sh plugins/slate/slate.json dist/slate.html
python3 -B simulator/check.py
```

Open either HTML file in a browser. The preview works offline. To try [your own description](../docs/ui-pack.zh-CN.md), replace the JSON path and choose an output file ending in `.html`. Running the command again replaces the output.

- Switch between the pages the pack implements. Pick a row or click one of its hit regions to change the highlighted row.
- Enable **Hit regions** to inspect the geometry used for taps.
- On **Focus mode**, try **Replay** or drag the timeline to inspect the entry transition. The sample photo menus are static. A pack with a duration of zero has a single frame per row.

The [pack compiler](../tools/ui_pack.py) produces a temporary card package. A [C host](preview.c) loads it with `zu_scan`, opens it with `zu_open` and samples the entry transition with `zp_transition` and `zp_compose`. It captures up to 21 frames per selection and embeds only numeric data in the viewer. Errors such as a missing row resource or an overflowing command list stop preview generation.

The synthetic menu supplies seven photo rows, three focus options and seven parent rows on a 720 × 480 canvas. The browser approximates text and icons with local fonts and symbols. Row selection is a preview control. The viewer does not execute camera actions, dispatch hardware events, load LVGL or measure display performance.
