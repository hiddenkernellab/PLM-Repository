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
    def test_nexovr_version_label_and_release(self):
        before = copy.deepcopy(self.current)
        new = copy.deepcopy(self.current)
        row = self.row(new, "nexovr")
        version = "v99.99.99"
        url = f"https://github.com/Lilpez/NexoVR/releases/download/{version}/NexoVR-PS5.elf"
        row.update(version=version, name=f"NexoVR {version} BETA",
                   url=url, source_direct=url, checksum="a" * 64)
        validate(new, before)

        for changes in (
            {"name": "Different product"},
            {"name": "NexoVR v0.0.0 BETA"},
            {"filename": "other.elf", "url": url.replace("NexoVR-PS5.elf", "other.elf"),
             "source_direct": url.replace("NexoVR-PS5.elf", "other.elf")},
            {"url": url.replace("Lilpez/", "other/"),
             "source_direct": url.replace("Lilpez/", "other/")},
            {"source_direct": url.replace("v99.99.99", "v99.99.98")},
            {"checksum": "invalid"},
            {"icon_key": "unrelated-icon"},
        ):
            with self.subTest(changes=changes):
                invalid = copy.deepcopy(new)
                self.row(invalid, "nexovr").update(changes)
                with self.assertRaises(ValueError):
                    validate(invalid, before)

    def test_leonida_exact_filename_repair(self):
        new = copy.deepcopy(self.current)
        before = copy.deepcopy(self.current)
        old = self.row(before, "leonida-menu")
        row = self.row(new, "leonida-menu")
        digest = "c9742632003c7fa05a2c5fd17c2bd7265b35b3653144b91c15c639babd41abbc"
        bad_url = "https://raw.githubusercontent.com/hiddenkernellab/PLM-Repository/main/LeonidaLoader_v0.7.1.elf"
        old.update(version="v7.1.1", filename="LeonidaLoader_v0.7.1.elf", url=bad_url, source_direct=bad_url, checksum=digest)
        row.update(version="v7.1.2", checksum=digest)
        validate(new, before)
        old["checksum"] = "0" * 64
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
