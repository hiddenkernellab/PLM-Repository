#!/usr/bin/env python3
"""HiddenKernelLab PLM — actualización acumulativa 2026-11-29.

Sustituir actualizador.py en la raíz del repositorio. Conserva íntegra la
lógica del main comprobado, fijada por commit y hash Git, y añade PrefBar
más las cinco variantes Fan Target, GTA VI Web Menu y ChronicInjector.
No hace push ni modifica autoload.
Uso: python actualizador.py [--offline] [--dry-run]
Python 3.10+. El checkout del workflow incluye el historial (fetch-depth: 0).
"""
from __future__ import annotations

import argparse
import hashlib
import io
import json
import re
import subprocess
import sys
import urllib.request
import zipfile
from datetime import date
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parent
BASE_COMMIT = '6b574f3615f38f5c922f27a533ac69b338851c53'
BASE_BLOB = '253742244e7e684190fee4825c82d1da06d35e5d'
BASE_URL = f'https://raw.githubusercontent.com/hiddenkernellab/PLM-Repository/{BASE_COMMIT}/actualizador.py'
REPO_URL = 'https://raw.githubusercontent.com/hiddenkernellab/PLM-Repository/main/'
PREF_REPO = 'X1NONs/PrefBar'
FAN_REPO = 'drakmor/fan_target'
WEB_REPO = 'firmanjml/gta6-web-menu'
CHRONIC_REPO = 'StonedModder/ChronicInjector'
NEW_IDS = {'gta6-web-menu', 'chronicinjector'}
FAN_TEMPS = (85, 80, 75, 70, 65)
MAX_ELF = 32 * 1024 * 1024
MAX_ZIP = 32 * 1024 * 1024
SHA = re.compile(r'[0-9a-f]{64}')
STABLE_TAG = re.compile(r'v?\d+(?:\.\d+){1,3}')
# Releases oficiales comprobadas el 28-11-2026. Los bytes se comprueban
# antes de incorporar las entradas; estos pins permiten operar si la API falla.
PREF_PIN = {'tag_name': 'v0.3.1', 'published_at': '2026-11-24', 'assets': [{
    'name': 'Prefbar_V0.3.1.elf', 'state': 'uploaded', 'size': 1099552,
    'digest': 'sha256:b876836d4597e28e519ae6bc80df0eeceefde2e8648491c66d4983a779dff134',
    'browser_download_url': 'https://github.com/X1NONs/PrefBar/releases/download/v0.3.1/Prefbar_V0.3.1.elf'}]}
FAN_PIN = {'tag_name': '0.1', 'published_at': '2026-08-04', 'assets': [{
    'name': 'fan-target.zip', 'state': 'uploaded', 'size': 140728,
    'digest': 'sha256:6006a16f6862829d2c0a6dcf686e593c717fe3792d838ad79d298aa58d4b3c75',
    'browser_download_url': 'https://github.com/drakmor/fan_target/releases/download/0.1/fan-target.zip'}]}


# Metadatos de releases oficiales comprobados el 29-11-2026.
# Web Menu v0.3.0 es una pre-release explícitamente autorizada; futuras
# pre-releases requieren revisión manual. No se publica sin verificar bytes.
WEB_PIN = {'tag_name': 'v0.3.0', 'published_at': '2026-11-29',
    'prerelease': True, 'assets': [{
    'name': 'gta6-web-menu.elf', 'state': 'uploaded', 'size': 345360,
    'digest': 'sha256:96ed25e95ca4ee391d95d7c7518f725f64b45ebf651b5a539e9a712d3902604f',
    'browser_download_url': 'https://github.com/firmanjml/gta6-web-menu/releases/download/v0.3.0/gta6-web-menu.elf'}]}
CHRONIC_PIN = {'tag_name': 'v1.0.0', 'published_at': '2026-11-28', 'assets': [{
    'name': 'chronicinjector.elf', 'state': 'uploaded', 'size': 1899824,
    'digest': 'sha256:c484a534990ea19c7cc3231255b8329779bc688e1616a5eeb284287c31b591ac',
    'browser_download_url': 'https://github.com/StonedModder/ChronicInjector/releases/download/v1.0.0/chronicinjector.elf'}]}


def git_blob(data):
    return hashlib.sha1(b'blob ' + str(len(data)).encode('ascii') + b'\0' + data).hexdigest()


def load_base(offline):
    """Carga exactamente el actualizador aprobado, no el main mutable."""
    try:
        data = subprocess.check_output(
            ['git', 'show', f'{BASE_COMMIT}:actualizador.py'], cwd=ROOT,
            stderr=subprocess.DEVNULL, timeout=15)
    except (OSError, subprocess.SubprocessError):
        if offline:
            raise RuntimeError('Modo offline requiere el commit base en el historial Git local.')
        req = urllib.request.Request(BASE_URL, headers={'User-Agent': 'HiddenKernelLab-PLM'})
        with urllib.request.urlopen(req, timeout=20) as response:
            data = response.read(1024 * 1024 + 1)
    if len(data) > 1024 * 1024 or git_blob(data) != BASE_BLOB:
        raise ValueError('El actualizador base no coincide con el blob Git aprobado; se aborta.')
    ns = {'__name__': '_hkl_base_20261128', '__file__': str(ROOT / 'actualizador.py')}
    exec(compile(data, str(ROOT / 'actualizador.py') + ' (base fijada)', 'exec'), ns)
    return ns


def release_options(base, repo, pin, matcher, maximum, *, allow_pinned_prerelease=False):
    try:
        releases = base['release_json'](repo)
    except (OSError, ValueError, TypeError) as exc:
        print(f'AVISO {repo}: API no disponible ({exc}); se comprueba el pin oficial.')
        releases = []
    options = []
    seen = set()
    for rel in [*releases, pin]:
        tag = str(rel.get('tag_name', ''))
        if not STABLE_TAG.fullmatch(tag) or rel.get('draft'):
            continue
        if rel.get('prerelease') and not (allow_pinned_prerelease and tag == pin['tag_name']):
            continue
        key = base['version_key'](tag)
        if key is None or key < base['version_key'](pin['tag_name']):
            continue
        published = str(rel.get('published_at') or '')[:10]
        try:
            date.fromisoformat(published)
        except ValueError:
            continue
        matches = []
        for asset in rel.get('assets', []):
            name = str(asset.get('name', ''))
            url = str(asset.get('browser_download_url', ''))
            digest = str(asset.get('digest', ''))
            size = asset.get('size')
            if (matcher(name, tag) and asset.get('state') == 'uploaded'
                    and isinstance(size, int) and 64 <= size <= maximum
                    and url == f'https://github.com/{repo}/releases/download/{tag}/{name}'
                    and digest.startswith('sha256:') and SHA.fullmatch(digest[7:])):
                matches.append((name, url, digest[7:], size))
        if len(matches) == 1:
            name, url, digest, size = matches[0]
            # El pin conocido no se sustituye si se modifica el asset del mismo tag.
            if key == base['version_key'](pin['tag_name']):
                a = pin['assets'][0]
                if (url, digest, size) != (a['browser_download_url'], a['digest'][7:], a['size']):
                    print(f'AVISO {repo} {tag}: asset publicado distinto del pin aprobado.')
                    continue
            if (tag, digest) not in seen:
                options.append((key, tag, published, name, url, digest, size))
                seen.add((tag, digest))
    return sorted(options, reverse=True)


def elf_hash(data):
    if (not 64 <= len(data) <= MAX_ELF or data[:6] != b'\x7fELF\x02\x01'
            or int.from_bytes(data[18:20], 'little') != 62):
        raise ValueError('No es un ELF x86-64 little endian válido')
    return hashlib.sha256(data).hexdigest()


def fetch_asset(base, url, digest, size, maximum):
    data = base['read_public'](url, maximum)
    if len(data) != size or hashlib.sha256(data).hexdigest() != digest:
        raise ValueError('Tamaño o SHA-256 oficial no coinciden')
    return data


def entry(old, ident, name, filename, version, category, source, url, digest, day, description):
    out = dict(old or {})
    out.update(id=ident, icon_key=out.get('icon_key') or ident, name=name,
               filename=filename, version=version, category=category, source=source,
               url=url, source_direct=url, checksum=digest, last_update=day,
               description=description)
    return out


def update_prefbar(base, entries):
    ident = 'prefbar'
    old = entries.get(ident)
    for key, tag, day, name, url, digest, size in release_options(
            base, PREF_REPO, PREF_PIN,
            lambda n, t: n.lower() == f'prefbar_v{t.lstrip("v")}.elf', MAX_ELF):
        if old:
            previous = base['version_key'](old.get('version'))
            if previous is None or previous >= key:
                return
        try:
            if elf_hash(fetch_asset(base, url, digest, size, MAX_ELF)) != digest:
                raise ValueError('SHA-256 del ELF no coincide')
            entries[ident] = entry(old, ident, 'PrefBar (monitor de rendimiento)', name,
                tag, 'UTILIDADES', f'https://github.com/{PREF_REPO}/releases', url, digest, day,
                'NO AUTOCARGAR hasta probar. Monitor de FPS, frametime, 1% lows, temperaturas, '
                'frecuencias, ventilador, consumo y memoria. Desde v0.3.1 incluye configuración '
                'web en puerto 8998 sin autenticación; utilizar sólo en LAN de confianza. '
                'El autor declara compatibilidad prevista FW 4.xx–13.xx para v0.3.1. '
                'No combinar con otro overlay sin comprobar estabilidad. Sin prueba física propia.')
            print(f'PREFBAR {tag}: ELF y SHA-256 comprobados')
            return
        except (OSError, ValueError, TypeError, KeyError) as exc:
            print(f'AVISO PrefBar {tag}: {exc}; no se incorpora esa versión.')


def extract_fan(data):
    """Sólo extrae en memoria los cinco ELF previstos; nunca usa extractall."""
    expected = {f'fan_target_{t}c.elf' for t in FAN_TEMPS}
    members = {}
    manifest = None
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        if len(z.infolist()) > 128:
            raise ValueError('Demasiados miembros en el ZIP')
        for info in z.infolist():
            path = PurePosixPath(info.filename)
            if (path.is_absolute() or '..' in path.parts or '\\' in info.filename):
                raise ValueError('Ruta ZIP insegura')
            if info.is_dir():
                continue
            if path.name in expected:
                if path.name in members or not 64 <= info.file_size <= MAX_ELF:
                    raise ValueError('Variante ELF duplicada o de tamaño inválido')
                members[path.name] = z.read(info)
            elif path.name.lower() == 'sha256sums.txt':
                if manifest is not None or info.file_size > 64 * 1024:
                    raise ValueError('Manifiesto duplicado o demasiado grande')
                manifest = z.read(info).decode('utf-8-sig')
        if set(members) != expected:
            raise ValueError('No están las cinco variantes ELF oficiales')
    hashes = {name: elf_hash(raw) for name, raw in members.items()}
    if manifest is not None:
        reported = {}
        for line in manifest.splitlines():
            m = re.fullmatch(r'([0-9a-fA-F]{64})\s+\*?(.+)', line.strip())
            if m:
                name = PurePosixPath(m[2]).name
                if name in expected:
                    if name in reported:
                        raise ValueError('Checksum duplicado en manifiesto')
                    reported[name] = m[1].lower()
        if reported != hashes:
            raise ValueError('SHA-256 internos del ZIP no coinciden')
    # Si no hay manifiesto, el SHA-256 oficial del ZIP ya autentica sus bytes.
    return members, hashes


def fan_relpath(tag, name):
    return Path('payloads') / 'fan-target' / tag / name


def fan_id(temp):
    return f'fan-target-{temp}c'


def update_fan(base, entries, staged):
    olds = [entries.get(fan_id(t)) for t in FAN_TEMPS]
    for key, tag, day, _, url, digest, size in release_options(
            base, FAN_REPO, FAN_PIN, lambda n, t: n == 'fan-target.zip', MAX_ZIP):
        previous = [base['version_key'](x.get('version')) for x in olds if x]
        if any(p is None or p > key for p in previous):
            return
        if all(olds) and all(p == key for p in previous):
            try:
                if all(elf_hash((ROOT / fan_relpath(tag, f'fan_target_{t}c.elf')).read_bytes())
                       == entries[fan_id(t)].get('checksum') for t in FAN_TEMPS):
                    return
            except (OSError, ValueError):
                pass
        try:
            members, hashes = extract_fan(fetch_asset(base, url, digest, size, MAX_ZIP))
            additions, files = {}, {}
            for t in FAN_TEMPS:
                ident = fan_id(t)
                name = f'fan_target_{t}c.elf'
                relpath = fan_relpath(tag, name)
                direct = REPO_URL + relpath.as_posix()
                old = entries.get(ident)
                if (old and base['version_key'](old.get('version')) == key
                        and old.get('checksum') != hashes[name]):
                    raise ValueError(f'La variante existente {ident} tiene otro hash para el mismo tag')
                additions[ident] = entry(old, ident, f'Fan Target {t} °C (Drakmor)', name,
                    tag, 'SISTEMA', f'https://github.com/{FAN_REPO}/releases', direct,
                    hashes[name], day,
                    f'NO AUTOCARGAR hasta probar. Temperatura objetivo {t} °C; conserva el control '
                    'automático del ventilador y comprueba el objetivo cada dos segundos. '
                    'El autor recomienda empezar por 85 °C. Usar una sola variante y no combinar '
                    'con otros controladores de ventilador. ELF extraído del ZIP oficial verificado '
                    'y alojado en HiddenKernel. Compatibilidad no comprobada físicamente.')
                path = ROOT / relpath
                if not path.exists() or path.read_bytes() != members[name]:
                    files[path] = members[name]
            entries.update(additions)
            staged.update(files)
            print(f'FAN TARGET {tag}: cinco ELF x86-64 verificados; SHA-256 del ZIP oficial comprobado.')
            return
        except (OSError, ValueError, TypeError, KeyError, zipfile.BadZipFile, RuntimeError) as exc:
            print(f'AVISO Fan Target {tag}: {exc}; se conserva el catálogo anterior.')


# Ambos proyectos se añaden exclusivamente desde los assets ELF originales.
# El actualizador no modifica el autoload ni ejecuta los binarios descargados.
NEW_SPECS = (
    ('gta6-web-menu', 'GTA VI Web Menu (EXPERIMENTAL)', WEB_REPO, WEB_PIN,
     'gta6-web-menu.elf', 'TRUCOS / PARTIDAS', True,
     'EXPERIMENTAL. NO AUTOCARGAR. Menú web para GTA VI modo historia. '
     'En v0.3.0: PPSA38500 v01.002.001, ps5debug-NG 1.3.2 previo y elfldr; '
     'panel en puerto 8744 sin autenticación, usar sólo en LAN de confianza. '
     'Dinero, salud, resistencia, clima, hora, vehículos (254 modelos) y búsqueda policial. '
     'Pruebas físicas limitadas a FW 10.60; corrección de vehículos flotantes aún sin '
     'confirmar en consola; creación de peatones deshabilitada por cierres. '
     'No combinar con otros trainers/parches en la misma sesión. Guardar antes. '
     'Consultar notas de la versión instalada; sin prueba física propia.'),
    ('chronicinjector', 'ChronicInjector (SPRX loader)', CHRONIC_REPO, CHRONIC_PIN,
     'chronicinjector.elf', 'DESARROLLO / AVANZADO', False,
     'EXPERIMENTAL. NO AUTOCARGAR. Cargador autónomo de plugins SPRX en juegos '
     'en ejecución, derivado de sprxinj; no requiere HEN adicional si elfldr y '
     'lectura/escritura de kernel están disponibles. En v1.0.0 sólo probado en '
     'FW 13.60; otros firmwares sin validar. Catálogo INI y control local 9188; '
     'mantener desactivado el puerto remoto de desarrollo 9189. '
     'No incluye menús de GTA VI ni plugins. Usar exclusivamente plugins de confianza '
     'y no duplicar cargadores. Consultar notas de la versión instalada; sin prueba física propia.'),
)


def update_new_elfs(base, entries):
    for ident, title, repo, pin, filename, category, allow_pre, desc in NEW_SPECS:
        old = entries.get(ident)
        try:
            options = release_options(base, repo, pin, lambda n, t: n == filename,
                                      MAX_ELF, allow_pinned_prerelease=allow_pre)
            for key, tag, day, name, url, digest, size in options:
                if old:
                    previous = base['version_key'](old.get('version'))
                    if previous is None or previous >= key:
                        break  # Sin downgrades ni sustitución de tags desconocidos.
                try:
                    data = fetch_asset(base, url, digest, size, MAX_ELF)
                    if elf_hash(data) != digest:
                        raise ValueError('SHA-256 del ELF no coincide')
                    entries[ident] = entry(old, ident, title, name, tag, category,
                        f'https://github.com/{repo}/releases', url, digest, day, desc)
                    print(f'{ident} {tag}: ELF x86-64 y SHA-256 comprobados')
                    break
                except (OSError, ValueError, TypeError, KeyError) as exc:
                    print(f'AVISO {ident} {tag}: {exc}; no se incorpora esta versión.')
        except (OSError, ValueError, TypeError, KeyError) as exc:
            print(f'AVISO {ident}: {exc}; se conserva el catálogo anterior.')


def transform(base, catalog, icons, offline):
    # Evita que la rutina genérica actualice estos IDs antes de nuestra validación
    # estricta. La totalidad de los restantes payloads utiliza el main original.
    original_refresh = base['refresh']
    base['refresh'] = lambda item, cache: (item if item['id'] == 'prefbar'
        or item['id'] in NEW_IDS
        or item['id'] in {fan_id(t) for t in FAN_TEMPS} else original_refresh(item, cache))
    try:
        newcat, newicons = base['transform'](catalog, icons, offline)
    finally:
        base['refresh'] = original_refresh
    entries = {x['id']: x for x in newcat['payloads']}
    staged = {}
    if not offline:
        update_prefbar(base, entries)
        update_fan(base, entries, staged)
        update_new_elfs(base, entries)
    order = {c: i for i, c in enumerate(base['CATEGORIES'])}
    newcat['payloads'] = sorted(entries.values(), key=lambda x: (
        order.get(x.get('category'), 999), str(x.get('name', '')).casefold()))
    for item in newcat['payloads']:
        k = item['icon_key']
        if not newicons['icons'].get(k):
            newicons['icons'][k] = base['icon_fallback']()
    base['validate'](newcat, newicons)
    return newcat, newicons, staged


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--offline', action='store_true', help='Sin API; conserva los payloads nuevos ya catalogados')
    ap.add_argument('--dry-run', action='store_true', help='Verifica y muestra los cambios sin escribir archivos')
    args = ap.parse_args()
    try:
        base = load_base(args.offline)
        cat_path, icon_path = ROOT / 'payloads.json', ROOT / 'icons.json'
        oldcat, oldicons = cat_path.read_bytes(), icon_path.read_bytes()
        cat, icons = json.loads(oldcat), json.loads(oldicons)
        newcat, newicons, staged = transform(base, cat, icons, args.offline)
        base['audit_catalog'](newcat)
        changes = [(p, p.read_bytes() if p.exists() else None, data) for p, data in staged.items()]
        for p, old, new in ((cat_path, oldcat, newcat), (icon_path, oldicons, newicons)):
            if json.loads(old) != new:
                changes.append((p, old, base['rendered'](new)))
        print(f'HiddenKernel: {len(cat["payloads"])} -> {len(newcat["payloads"])} entradas; archivos a modificar: '
              + (', '.join(str(p.relative_to(ROOT)) for p, _, _ in changes) or 'ninguno'))
        if args.dry_run:
            return 0
        done = []
        try:
            for p, old, new in changes:
                if (p.read_bytes() if p.exists() else None) != old:
                    raise RuntimeError(f'{p} cambió durante la ejecución')
                p.parent.mkdir(parents=True, exist_ok=True)
                base['atomic_bytes'](p, new)
                done.append((p, old, new))
        except BaseException:
            for p, old, new in reversed(done):
                if p.exists() and p.read_bytes() == new:
                    if old is None:
                        p.unlink()
                    else:
                        base['atomic_bytes'](p, old)
            raise
        return 0
    except (OSError, ValueError, KeyError, TypeError, RuntimeError) as exc:
        print(f'ERROR: {exc}', file=sys.stderr)
        return 1


if __name__ == '__main__':
    raise SystemExit(main())
