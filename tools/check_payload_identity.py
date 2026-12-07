#!/usr/bin/env python3
"""Reject accidental identity changes for tools with installed clients.

Use the published catalog as baseline. Version, checksum, release notes and
description may change; installed identity and download path must not.
Explicit migrations require a separately reviewed baseline change.
"""
import json
import sys
from pathlib import Path

FIELDS = ("id", "name", "filename", "url", "source_direct", "icon_key")
PINNED = {
    "hiddenkernel-4stores": {
        "name": "HiddenKernel 5 Stores",
        "filename": "HiddenKernel-4Stores.elf",
        "url": "https://github.com/hiddenkernellab/PLM-Repository/releases/download/hiddenkernel-4stores-current/HiddenKernel-4Stores.elf",
        "source_direct": "https://github.com/hiddenkernellab/PLM-Repository/releases/download/hiddenkernel-4stores-current/HiddenKernel-4Stores.elf",
        "icon_key": "hiddenkernel-4stores",
    },
    "leonida-menu": {
        "name": "Leonida Menu (GTA VI)",
        "filename": "LeonidaLoader_v0.6.elf",
        "url": "https://raw.githubusercontent.com/hiddenkernellab/PLM-Repository/main/LeonidaLoader_v0.6.elf",
        "source_direct": "https://raw.githubusercontent.com/hiddenkernellab/PLM-Repository/main/LeonidaLoader_v0.6.elf",
        "icon_key": "leonida-menu",
    },
}

def index(catalog):
    result = {}
    for entry in catalog["payloads"]:
        ident = entry.get("id")
        if not isinstance(ident, str) or not ident or ident in result:
            raise ValueError(f"Missing or duplicate ID: {ident!r}")
        result[ident] = entry
    return result

def validate(current, previous=None):
    rows = index(current)
    for ident, expected in PINNED.items():
        if ident not in rows:
            raise ValueError(f"Pinned ID removed: {ident}")
        for key, value in expected.items():
            if rows[ident].get(key) != value:
                raise ValueError(f"Identity changed: {ident}.{key}")
    if previous is not None:
        before = index(previous)
        for ident in before.keys() & rows.keys():
            for field in FIELDS:
                if before[ident].get(field) != rows[ident].get(field):
                    raise ValueError(f"Identity changed: {ident}.{field}")
        # Detect a new ID reusing an existing filename, URL or icon key.
        for ident in rows.keys() - before.keys():
            for old_id, old in before.items():
                for field in ("filename", "url", "source_direct", "icon_key"):
                    value = old.get(field)
                    if value and rows[ident].get(field) == value:
                        raise ValueError(f"New ID {ident} reuses {old_id}.{field}")

if __name__ == "__main__":
    if len(sys.argv) not in (2, 3):
        raise SystemExit("usage: check_payload_identity.py CURRENT [PREVIOUS]")
    load = lambda path: json.loads(Path(path).read_text(encoding="utf-8"))
    validate(load(sys.argv[1]), load(sys.argv[2]) if len(sys.argv) == 3 else None)
    print("Catalog identity check passed")
