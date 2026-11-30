#!/usr/bin/env python3
"""HiddenKernel PLM — actualización acumulativa 2026-11-30.
Conserva el actualizador del 29-11 por commit y blob Git verificados.
Añade Kstuff-NG como entrada independiente, beta y sin autoload.
Uso: python actualizador.py [--offline] [--dry-run]
Requiere el historial Git o acceso al archivo base fijado.
"""
from __future__ import annotations
import hashlib
import re
import subprocess
import sys
import urllib.request
from datetime import date
from pathlib import Path

ROOT = Path(__file__).resolve().parent
PREV_COMMIT = 'e18e1d4671268b68b5b0626575de2e450de41ee5'
PREV_BLOB = 'e0811a323365c6099cf3f3604de552103810d0ef'
PREV_URL = f'https://raw.githubusercontent.com/hiddenkernellab/PLM-Repository/{PREV_COMMIT}/actualizador.py'
REPO = 'EchoStretch/kstuff-ng'
IDENT = 'kstuff-ng'
MIN_TAG = 'v1.00'
ELF_NAME = re.compile(r'kstuff(?:[-_]?ng)?(?:[-_]v?\d+(?:\.\d+){1,3})?\.elf', re.I)


def load_previous(offline):
    try:
        data = subprocess.check_output(['git', 'show', f'{PREV_COMMIT}:actualizador.py'], cwd=ROOT,
                                       stderr=subprocess.DEVNULL, timeout=15)
    except (OSError, subprocess.SubprocessError):
        if offline:
            raise RuntimeError('Offline requiere el commit anterior en el historial Git local.')
        req = urllib.request.Request(PREV_URL, headers={'User-Agent': 'HiddenKernelLab-PLM'})
        with urllib.request.urlopen(req, timeout=20) as response:
            data = response.read(1024 * 1024 + 1)
    actual = hashlib.sha1(b'blob ' + str(len(data)).encode('ascii') + b'\0' + data).hexdigest()
    if len(data) > 1024 * 1024 or actual != PREV_BLOB:
        raise ValueError('El blob del actualizador anterior no coincide; se aborta.')
    ns = {'__name__': '_hkl_prev_20261129', '__file__': str(ROOT / 'actualizador.py')}
    exec(compile(data, str(ROOT / 'actualizador.py') + ' (anterior fijado)', 'exec'), ns)
    return ns


def update_ng(prev, base, entries):
    old = entries.get(IDENT)
    try:
        options = []
        for rel in base['release_json'](REPO):
            tag = str(rel.get('tag_name', ''))
            if rel.get('draft') or not prev['STABLE_TAG'].fullmatch(tag):
                continue
            if rel.get('prerelease') and tag != MIN_TAG:
                continue
            key = base['version_key'](tag)
            if key is None or key < base['version_key'](MIN_TAG):
                continue
            notes = str(rel.get('name') or '') + '\n' + str(rel.get('body') or '')
            if tag != MIN_TAG and re.search(r'\b(?:alpha|beta|experimental|release candidate)\b', notes, re.I):
                continue
            day = str(rel.get('published_at') or '')[:10]
            try:
                date.fromisoformat(day)
            except ValueError:
                continue
            matches = []
            for asset in rel.get('assets', []):
                name = str(asset.get('name', ''))
                url = str(asset.get('browser_download_url', ''))
                digest = str(asset.get('digest', ''))
                size = asset.get('size')
                if (ELF_NAME.fullmatch(name) and asset.get('state') == 'uploaded'
                        and isinstance(size, int) and 64 <= size <= prev['MAX_ELF']
                        and url == f'https://github.com/{REPO}/releases/download/{tag}/{name}'
                        and digest.startswith('sha256:') and prev['SHA'].fullmatch(digest[7:])):
                    matches.append((name, url, digest[7:], size))
            if len(matches) != 1:
                print(f'AVISO Kstuff-NG {tag}: falta un ELF oficial inequívoco con SHA-256.')
                continue
            options.append((key, tag, day, *matches[0]))
        for key, tag, day, name, url, digest, size in sorted(options, reverse=True):
            if old:
                oldkey = base['version_key'](old.get('version'))
                if oldkey is None or oldkey >= key:
                    return
            try:
                data = prev['fetch_asset'](base, url, digest, size, prev['MAX_ELF'])
                if prev['elf_hash'](data) != digest:
                    raise ValueError('SHA-256 del ELF no coincide')
                beta = tag == MIN_TAG
                label = 'BETA' if beta else 'SIN VALIDAR'
                detail = ('v1.00 BETA: firmware 1.00-13.60; FPKG integrado para 12.00-13.60 según el autor. '
                          if beta else 'Consultar compatibilidad en las notas oficiales. ')
                entries[IDENT] = prev['entry'](old, IDENT, f'KStuff-NG (EchoStretch) {tag} {label}',
                    name, tag, 'DESARROLLO / AVANZADO', f'https://github.com/{REPO}/releases',
                    url, digest, day, detail + 'NO AUTOCARGAR. Rama independiente; no combinar con otro '
                    'KStuff ni HEN que lo incluya. Sin prueba física propia; detener pruebas si aparece KP.')
                print(f'Kstuff-NG {tag}: ELF x86-64 y SHA-256 oficial comprobados')
                return
            except (OSError, ValueError, TypeError, KeyError) as exc:
                print(f'AVISO Kstuff-NG {tag}: {exc}; no se incorpora esa versión.')
    except (OSError, ValueError, TypeError, KeyError) as exc:
        print(f'AVISO Kstuff-NG: {exc}; se conserva el catálogo anterior.')


def install_extension(prev):
    original = prev['transform']
    def transform(base, catalog, icons, offline):
        # Impide que la actualización genérica sustituya la nueva rama.
        refresh = base['refresh']
        base['refresh'] = lambda item, cache: item if item['id'] == IDENT else refresh(item, cache)
        try:
            newcat, newicons, staged = original(base, catalog, icons, offline)
        finally:
            base['refresh'] = refresh
        if offline:
            return newcat, newicons, staged
        entries = {x['id']: x for x in newcat['payloads']}
        update_ng(prev, base, entries)
        order = {c: i for i, c in enumerate(base['CATEGORIES'])}
        newcat['payloads'] = sorted(entries.values(), key=lambda x: (order.get(x.get('category'), 999), str(x.get('name', '')).casefold()))
        if IDENT in entries:
            k = entries[IDENT]['icon_key']
            if not newicons['icons'].get(k):
                newicons['icons'][k] = base['icon_fallback']()
        base['validate'](newcat, newicons)
        return newcat, newicons, staged
    prev['transform'] = transform


def main():
    if '-h' in sys.argv or '--help' in sys.argv:
        print(__doc__)
        return 0
    try:
        prev = load_previous('--offline' in sys.argv)
        install_extension(prev)
        return prev['main']()
    except (OSError, ValueError, KeyError, TypeError, RuntimeError) as exc:
        print(f'ERROR: {exc}', file=sys.stderr)
        return 1


if __name__ == '__main__':
    raise SystemExit(main())
