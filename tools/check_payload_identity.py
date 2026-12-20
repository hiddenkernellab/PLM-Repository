#!/usr/bin/env python3
"""Reject accidental identity changes for tools with installed clients.

Use the published catalog as baseline. Version, checksum, release notes and
description may change. Pinned identities and stable paths remain protected;
ordinary GitHub release assets may change only with a matching version update.
Explicit migrations require a separately reviewed baseline change.
"""
import json
import re
import sys
from pathlib import Path

FIELDS = ("id", "name", "filename", "url", "source_direct", "icon_key")
PINNED = {
    "hiddenkernel-4stores": {
        "name": "HiddenKernel Stores",
        "filename": "HiddenKernel-4Stores.elf",
        "url": "https://github.com/hiddenkernellab/PLM-Repository/releases/download/hiddenkernel-4stores-v2.0.5/HiddenKernel-4Stores.elf",
        "source_direct": "https://github.com/hiddenkernellab/PLM-Repository/releases/download/hiddenkernel-4stores-v2.0.5/HiddenKernel-4Stores.elf",
        "icon_key": "hiddenkernel-4stores",
    },
    "leonida-menu": {
        "name": "Leonida Menu (GTA VI)",
        "filename": "LeonidaLoader_v0.7.elf",
        "url": "https://raw.githubusercontent.com/hiddenkernellab/PLM-Repository/main/LeonidaLoader_v0.7.elf",
        "source_direct": "https://raw.githubusercontent.com/hiddenkernellab/PLM-Repository/main/LeonidaLoader_v0.7.elf",
        "icon_key": "leonida-menu",
    },
}

def versioned_release_update(old, new):
    """Allow a new release asset from the same upstream, not an identity migration."""
    source = old.get('source')
    if not isinstance(source, str) or source != new.get('source'):
        return False
    match = re.fullmatch(r'https://github\.com/([A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+)/releases/?', source)
    if not match:
        return False
    old_version, new_version = old.get('version'), new.get('version')
    if not all(isinstance(v, str) and re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9._-]*', v) for v in (old_version, new_version)) or old_version == new_version:
        return False
    prefix = f'https://github.com/{match.group(1)}/releases/download/'
    for row, version in ((old, old_version), (new, new_version)):
        url, direct = row.get('url'), row.get('source_direct')
        if not isinstance(url, str) or url != direct or not url.startswith(prefix + version + '/'):
            return False
        filename = url[len(prefix + version + '/'):]
        if not re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9._-]*\.elf', filename, re.IGNORECASE) or filename != row.get('filename'):
            return False
    if not re.fullmatch(r'[0-9a-f]{64}', str(new.get('checksum', ''))):
        return False
    previous, current = old['filename'], new['filename']
    if previous == current:
        return True
    # Accept only substitution of the exact old version token (with or without v).
    for a, b in ((old_version, new_version), (old_version.removeprefix('v'), new_version.removeprefix('v'))):
        if a and a != b and re.search(r'(?<![A-Za-z0-9])' + re.escape(a) + r'(?![A-Za-z0-9])', previous):
            if re.sub(r'(?<![A-Za-z0-9])' + re.escape(a) + r'(?![A-Za-z0-9])', lambda _: b, previous, count=1) == current:
                return True
    return False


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
            release_update = ident not in PINNED and versioned_release_update(before[ident], rows[ident])
            # Only the reviewed Stores 2.0 -> 2.0.1 URL migration. The exact
            # destination remains enforced by PINNED above.
            if ident == "hiddenkernel-4stores":
                old_url = "https://github.com/hiddenkernellab/PLM-Repository/releases/download/hiddenkernel-4stores-v2.0/HiddenKernel-4Stores.elf"
                release_update = (
                    before[ident].get("version") == "2.0"
                    and before[ident].get("checksum") == "b23570a6c9b62b17872415ae937f1ad99141ae467ae26752740ed92c5419473a"
                    and before[ident].get("url") == before[ident].get("source_direct") == old_url
                    and rows[ident].get("version") == "2.0.1"
                    and rows[ident].get("checksum") == "5dfb2dc83e1c8c1badfacf774d999b8b309497441f361dcfcf435591b4dc1078"
                )
            # Reviewed one-time migration: same verified official ELF, original filename.
            if ident == "leonida-menu":
                old_url = "https://raw.githubusercontent.com/hiddenkernellab/PLM-Repository/main/LeonidaLoader_v0.6.elf"
                new_url = "https://raw.githubusercontent.com/hiddenkernellab/PLM-Repository/main/LeonidaLoader_v0.7.elf"
                release_update = (
                    before[ident].get("version") == "v0.7.1"
                    and rows[ident].get("version") == "v0.7.2"
                    and before[ident].get("checksum") == rows[ident].get("checksum") == "8a7cc4e7c699fc5e37c3a34ff84a8e329d000f04d2433672d8604b1e12a035b9"
                    and before[ident].get("filename") == "LeonidaLoader_v0.6.elf"
                    and rows[ident].get("filename") == "LeonidaLoader_v0.7.elf"
                    and before[ident].get("url") == before[ident].get("source_direct") == old_url
                    and rows[ident].get("url") == rows[ident].get("source_direct") == new_url
                )
                # Repair the exact erroneous 0.7.1 filename migration; keep the pinned identity.
                release_update = release_update or (
                    before[ident].get("version") == "v7.1.1"
                    and rows[ident].get("version") == "v7.1.2"
                    and before[ident].get("checksum") == rows[ident].get("checksum") == "c9742632003c7fa05a2c5fd17c2bd7265b35b3653144b91c15c639babd41abbc"
                    and before[ident].get("filename") == "LeonidaLoader_v0.7.1.elf"
                    and rows[ident].get("filename") == "LeonidaLoader_v0.7.elf"
                    and before[ident].get("url") == before[ident].get("source_direct") == "https://raw.githubusercontent.com/hiddenkernellab/PLM-Repository/main/LeonidaLoader_v0.7.1.elf"
                    and rows[ident].get("url") == rows[ident].get("source_direct") == new_url
                )
            # KStuff-NG uses an exact version token in its display name.
            # Never allow a different product name or an unverified release path.
            kstuff_version_label = (
                ident == 'kstuff-ng' and release_update
                and before[ident].get('source') == 'https://github.com/EchoStretch/kstuff-ng/releases'
                and before[ident].get('name') == f"KStuff-NG {before[ident]['version']} EXPERIMENTAL"
                and rows[ident].get('name') == f"KStuff-NG {rows[ident]['version']} EXPERIMENTAL"
            )
            # Reviewed one-time repair of the boot-test icon collision. IDs,
            # version, checksum and all other identity fields remain unchanged.
            boot_icon_repair = (
                ident == 'hiddenkernel-boot-test'
                and before[ident].get('icon_key') == 'hiddenkernel-4stores'
                and rows[ident].get('icon_key') == ident
                and before.get('hiddenkernel-4stores', {}).get('icon_key') == 'hiddenkernel-4stores'
                and rows.get('hiddenkernel-4stores', {}).get('icon_key') == 'hiddenkernel-4stores'
                and all(before[ident].get(f) == rows[ident].get(f) for f in (*FIELDS, 'version', 'checksum') if f != 'icon_key')
            )
            for field in FIELDS:
                if before[ident].get(field) != rows[ident].get(field):
                    if release_update and field in ('filename', 'url', 'source_direct'):
                        continue
                    if field == 'name' and kstuff_version_label:
                        continue
                    if field == 'icon_key' and boot_icon_repair:
                        continue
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
