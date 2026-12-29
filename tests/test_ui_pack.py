# SPDX-License-Identifier: GPL-3.0-only
from pathlib import Path
import importlib.util
import json
import struct
import unittest
import zlib

root = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('pack', root / 'tools/ui_pack.py')
pack = importlib.util.module_from_spec(spec)
spec.loader.exec_module(pack)


def example():
    md = (root/'docs/ui-pack.zh-CN.md').read_text(encoding='utf-8')
    return json.loads(md.split('```json\n')[1].split('```')[0])


class CardPackTests(unittest.TestCase):
    def test_example_and_bundled_designs(self):
        designs = [example()]
        for plugin in ('h22', 'slate'):
            source = root / 'plugins' / plugin / f'{plugin}.json'
            designs.append(json.loads(source.read_text(encoding='utf-8')))
        for doc in designs:
            with self.subTest(name=doc['name']):
                raw = pack.compile_ui(doc)
                self.assertEqual(raw, pack.compile_ui(doc))
                self.assertEqual(raw[:6], b'ZUIP\x01' + bytes([doc['id']]))
                self.assertEqual(len(raw), 80+32*struct.unpack_from('<H', raw, 10)[0])
                self.assertEqual(zlib.crc32(raw[:12]+bytes(4)+raw[16:]),
                                 struct.unpack_from('<I', raw, 12)[0])

    def test_dial_compatibility(self):
        doc = example()
        events = doc['pages']['focus']['events']
        events['dial'] = 'move'
        legacy = pack.compile_ui(doc)
        events['rear_dial'] = 'move'
        with self.assertRaises(ValueError):
            pack.compile_ui(doc)
        del events['dial']
        events['front_dial'] = 'default'
        self.assertEqual(pack.compile_ui(doc), legacy)
        events['front_dial'] = 'consume'
        current = pack.compile_ui(doc)
        self.assertEqual(current[4], 2)
        self.assertEqual(current[54:56], bytes([0, pack.ACTIONS.index('consume')]))
        self.assertEqual(current[56:], legacy[56:])
        self.assertEqual(zlib.crc32(current[:12]+bytes(4)+current[16:]),
                         struct.unpack_from('<I', current, 12)[0])

    def test_reject_wrong_type_slot_and_action(self):
        for key, value in [('id', True), ('id', 2), ('id', 3), ('id', 33), ('id', -1),
                           ('name', ' '), ('name', 'a/b'), ('name', 'x'*19),
                           ('duration_ms', 2001), ('easing', 'unknown'), ('pages', {})]:
            doc = example()
            doc[key] = value
            with self.assertRaises(ValueError):
                pack.compile_ui(doc)
        doc = example()
        doc['pages']['focus']['events']['ok'] = 'custom_callback'
        with self.assertRaises(ValueError):
            pack.compile_ui(doc)

    def test_reject_out_of_bounds_and_overflow(self):
        for field, value in [('step', [0, 200]), ('from', [-50, 0]), ('when', ['value','!value']),
                             ('op', 'native'), ('size', 300), ('track', [5, 0]), ('extra', 1)]:
            doc = example()
            doc['pages']['focus']['layers'][2][field] = value
            with self.assertRaises(ValueError):
                pack.compile_ui(doc)
        doc = example()
        doc['pages']['focus']['layers'] *= 30
        with self.assertRaises(ValueError):
            pack.compile_ui(doc)
