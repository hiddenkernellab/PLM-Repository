"""Offline regression tests for the catalog. No network or payload execution."""
import copy
import json
import sys
import unittest
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
import actualizador as updater

class CatalogStability(unittest.TestCase):
    def setUp(self):
        self.cat = json.loads((ROOT / 'payloads.json').read_text(encoding='utf-8'))
        self.icons = json.loads((ROOT / 'icons.json').read_text(encoding='utf-8'))

    def test_offline_preserves_ids_and_versions(self):
        with patch('urllib.request.urlopen', side_effect=AssertionError('network prohibited')):
            cat, icons, staged = updater.transform(self.cat, self.icons, True)
        before = {x['id']: x['version'] for x in self.cat['payloads']}
        after = {x['id']: x['version'] for x in cat['payloads']}
        self.assertEqual(before, after)
        self.assertFalse(staged)
        self.assertNotIn('payload-manager', after)
        self.assertIn('hkl-manager-updater', after)
        self.assertIn('nanodns', after)
        updater.validate(cat, icons)

    def test_bad_catalogs_rejected(self):
        for kind in ('duplicate', 'missing_essential', 'bad_sha', 'bad_url', 'missing_icon', 'retired'):
            with self.subTest(kind=kind):
                cat, icons = copy.deepcopy(self.cat), copy.deepcopy(self.icons)
                items = cat['payloads']
                if kind == 'duplicate':
                    items.append(copy.deepcopy(items[0]))
                elif kind == 'missing_essential':
                    cat['payloads'] = [x for x in items if x['id'] != 'nanodns']
                elif kind == 'bad_sha':
                    items[0]['checksum'] = 'bad'
                elif kind == 'bad_url':
                    items[0]['url'] = 'http://example.invalid/file'
                elif kind == 'missing_icon':
                    icons['icons'].pop(items[0]['icon_key'])
                elif kind == 'retired':
                    item = copy.deepcopy(items[0])
                    item.update(id='payload-manager', icon_key='payload-manager')
                    items.append(item)
                    icons['icons']['payload-manager'] = icons['icons'][items[0]['icon_key']]
                with self.assertRaises(ValueError):
                    updater.validate(cat, icons)

    def test_exclusion_only_removes_retired_entry_and_icon(self):
        cat, icons = copy.deepcopy(self.cat), copy.deepcopy(self.icons)
        item = copy.deepcopy(cat['payloads'][0])
        item.update(id='payload-manager', icon_key='payload-manager')
        cat['payloads'].append(item)
        icons['icons']['payload-manager'] = icons['icons'][self.cat['payloads'][0]['icon_key']]
        updater.exclude_retired(cat, icons)
        self.assertEqual(cat, self.cat)
        self.assertEqual(icons, self.icons)

if __name__ == '__main__':
    unittest.main()
