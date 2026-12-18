#!/usr/bin/env python3
"""Regression tests for reviewed catalog identity changes."""
import copy
import json
import unittest
from pathlib import Path
from check_payload_identity import validate

class IdentityRegression(unittest.TestCase):
    def setUp(self):
        self.current = json.loads((Path(__file__).resolve().parents[1] / "payloads.json").read_text())
    def row(self, cat, ident):
        return next(r for r in cat["payloads"] if r["id"] == ident)
    def test_kstuff_version_label(self):
        before = copy.deepcopy(self.current)
        new = copy.deepcopy(self.current)
        row = self.row(new, "kstuff-ng")
        old_version = row["version"]
        row["version"] = "v99.99"
        row["name"] = "KStuff-NG v99.99 EXPERIMENTAL"
        for field in ("url", "source_direct"):
            row[field] = row[field].replace("/" + old_version + "/", "/v99.99/")
        row["checksum"] = "a" * 64
        validate(new, before)
        row["name"] = "Different product"
        with self.assertRaises(ValueError):
            validate(new, before)
    def test_unique_catalog_icons(self):
        owners = {}
        for row in self.current["payloads"]:
            key = row["icon_key"]
            self.assertTrue(key, row["id"])
            self.assertNotIn(key, owners, f"{row['id']} shares {key} with {owners.get(key)}")
            owners[key] = row["id"]

    def test_boot_icon_repair(self):
        before = copy.deepcopy(self.current)
        self.row(before, "hiddenkernel-boot-test")["icon_key"] = "hiddenkernel-4stores"
        validate(self.current, before)
        new = copy.deepcopy(self.current)
        self.row(new, "hiddenkernel-boot-test")["icon_key"] = "unrelated-icon"
        with self.assertRaises(ValueError):
            validate(new, before)

if __name__ == "__main__":
    unittest.main()
