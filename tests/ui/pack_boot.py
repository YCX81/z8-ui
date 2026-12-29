# SPDX-License-Identifier: GPL-3.0-only
"""Reopen the card in a new process without linking any presentation design."""
from pathlib import Path
import json
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
exe = Path(sys.argv[1]).resolve()
slate = root / 'plugins/slate/slate.json'
h22 = root / 'plugins/h22/h22.json'
with tempfile.TemporaryDirectory() as td:
    work = Path(td)
    directory = work / 'FWEXT'
    directory.mkdir()

    def install(source):
        subprocess.run([sys.executable, '-B', root/'tools/ui_pack.py', source, directory], check=True)

    def boot(action, *ids):
        subprocess.run([exe, directory, action, *map(str, ids)], cwd=directory, check=True)

    install(slate)
    if len(sys.argv) > 2:
        (directory/'UI01.ZUI').write_bytes(Path(sys.argv[2]).read_bytes())
    else:
        install(h22)

    for lcd in (0, 1, 4):
        for evf in (0, 1, 4):
            boot('save', lcd, evf, lcd, evf)
            boot('read', lcd, evf, lcd, evf)

    boot('save', 1, 4, 1, 4)
    config = [directory/f'UISET{i}.CFG' for i in (0, 1)]
    snapshot = [path.read_bytes() for path in config]
    for slot, lcd, evf in [(1, 0, 4), (4, 1, 0)]:
        path = directory / f'UI{slot:02}.ZUI'
        original = path.read_bytes()
        path.unlink()
        boot('read', 1, 4, lcd, evf)
        path.write_bytes(original[:-1])
        boot('read', 1, 4, lcd, evf)
        corrupt = bytearray(original)
        corrupt[12] ^= 1  # CRC mismatch with the original length and body.
        path.write_bytes(corrupt)
        boot('read', 1, 4, lcd, evf)
        path.write_bytes(original)
        boot('read', 1, 4, 1, 4)
    (directory/'UI01.ZUI').unlink()
    (directory/'UI04.ZUI').unlink()
    boot('read', 1, 4, 0, 0)
    assert snapshot == [path.read_bytes() for path in config]

    # Preserve a third, independently customized v2 design for both dials.
    spec = json.loads(slate.read_text(encoding='utf-8'))
    spec.update(id=32, name='Test', duration_ms=350)
    for page in spec['pages'].values():
        page['layers'][0]['color'] = '#112233'
        page['events'].update(ok='back', up='previous', down='next', left='back',
                              right='activate', rear_dial='move', front_dial='move', drag='scroll')
    spec['pages']['photo']['events']['front_dial'] = 'consume'
    custom = work / 'custom.json'
    custom.write_text(json.dumps(spec), encoding='utf-8')
    install(custom)
    boot('save', 32, 32, 32, 32)
    boot('read', 32, 32, 32, 32)
    print('30 process starts, 9 stock/H22/Slate pairs, missing and bad packages, recovery and v2 dials OK')
