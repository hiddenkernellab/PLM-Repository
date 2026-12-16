#!/usr/bin/env python3
"""HiddenKernelLab PLM — actualizador consolidado del catálogo.
Python 3.10+. Un único punto de entrada, sin cargar código del historial Git.
Uso: python actualizador.py [--offline] [--dry-run]
Conserva las reglas y fuentes previamente publicadas. No ejecuta payloads.
"""
from __future__ import annotations

import argparse
import hashlib
import io
import zipfile
import base64
import copy
import json
import os
import re
import sys
import tempfile
from datetime import date
import urllib.request
from pathlib import Path, PurePosixPath
from urllib.parse import urlsplit

ROOT = Path(__file__).resolve().parent
CATALOG = ROOT / 'payloads.json'
ICONS = ROOT / 'icons.json'
SHA = re.compile(r'^[0-9a-f]{64}$')
TAG = re.compile(r'^[A-Za-z0-9][A-Za-z0-9._-]*$')
REPO = re.compile(r'^https://github\.com/([A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+)/releases/?$')
CATEGORIES = ('ESENCIALES', 'HEN / AIO', 'SISTEMA', 'ARCHIVOS / RED',
              'PKG / INSTALACION', 'JUEGOS / COMPATIBILIDAD', 'DESCARGAS / TIENDAS',
              'EMULADORES', 'MULTIMEDIA', 'MANDOS / AUDIO', 'TRUCOS / PARTIDAS',
              'PERSONALIZACION', 'UTILIDADES', 'DESARROLLO / AVANZADO')
# Exclusiones aprobadas por el mantenedor el 26-11-2026.
# Se aplican en cada ejecución; no se eliminan archivos de las consolas.
# np-fake-signin se conserva: migró a Forgejo, no está abandonado.
RETIRED = {
    'airpsx', 'jailbreak-store', 'ps5-file-explorer', 'zftpd-zhttp',
    # Personalización (6)
    'liveshell', 'ps5-signal', 'ps5-syslang', 'ps5-tabshifter',
    'ps5-theme', 'ps5-wallpaper-modder',
    # Solapamientos y herramientas prescindibles (13)
    'fgg-unpack', 'unrar-ps5', 'bfpilot',
    'zftpd', 'pkg-receiver', 'singledpi', 'ps5lm',
    'ps5library-agent-rdiol12', 'fgg-xsense', 'puckbridgeps5',
    'nuvio-ps5', 'ps-play',
    # Alternativas y herramientas específicas (9)
    'pizza-hen', 'etahen-13.60', 'pegasus-dl', 'ps5-aria2',
    'spectrum-library', 'legacyjb', 'romm-sync', 'kura-loader',
    'ps5-fan-control',
    # Segunda limpieza aprobada tras comparar el catálogo de Juan.
    'ps5-linux-loader', 'kylin-core', 'ps5-hardware-overlay',
    # Retiradas aprobadas 2 y 3 de diciembre; también tras las extensiones.
    'fgg-playpods', 'fan-target-65c', 'fan-target-70c', 'fan-target-75c',
    'payload-manager',
    # Retiradas temporales aprobadas el 04-12-2026; revisar antes de reincorporar.
    'ps5-memcard', 'ps5-kbm-bridge',
    # Segunda limpieza aprobada 05-12-2026.
    'ps4mount',
    'ps5-app-dumper',
    'ps5-dump-forge',
    'ps5-library',
    'recompstore',
    'tom-ps5-usbnet',
    # Limpieza aprobada 05-12-2026; no reincorporar sin autorización.
    'apr-emu-updater',
    'cheatrunner',
    'chronicinjector',
    'common-fps-for-ps5',
    'davinci-core',
    'elfldr',
    'etahen',
    'fbneo-ps5',
    'genesis-plus-gx-ps5',
    'gta6-web-menu',
    'gtavi-fps-unlocker',
    'hyperhen',
    'kstuff-dr-experimental',
    'kstuff-dr-test8-rest',
    'kstuff-lite',
    'kstuff-lite-110',
    'lpz-framegen',
    'lz4-compression',
    'mediaplayerclassic-ps5',
    'orbit-store',
    'poords4',
    'prefbar',
    'ps5-60fps',
    'ps5-fsr-framegen',
    'ps5-game-compressor',
    'ps5sx2-helper',
    'ps5sx2-installer',
    'snes9x-ps5',
    'xpsemu-helper',
}

def is_retired(item):
    return item.get('id') in RETIRED or item.get('category') == 'EMULADORES'

# La auditoría sólo informa: nunca incorpora IDs a RETIRED por antigüedad.
REVIEW_DAYS = 90
CANDIDATE_DAYS = 180
# Conservar las decisiones anteriores para ramas especiales. No confundir
# instaladores y helpers, builds PS4/PS5, forks o releases de nomenclatura distinta.
# Leonida: archivo recibido manualmente, sin feed de releases oficial verificable.
MANUAL = {'leonida-menu', 'ps5sx2-helper', 'ps5sx2-installer',
          'pldmgr-install-update', 'ps5-hardware-overlay', 'ps5-linux-loader',
          'hiddenkernel-4stores', 'kstuff-fpkg', 'kstuff-lite-110',
          'kstuff-dr-experimental', 'kstuff-dr-test8-rest', 'etahen', 'np-fake-signin'}
# SHA-256 publicados por los respectivos autores en los assets oficiales.
# El catálogo previo de itsPLK coincide con los hashes de Lite y ShadowMountPlus.
# No hay garantía de estabilidad por el mero hecho de tener un SHA-256.
PINS = {
    'hyperhen': ('HyperHEN (EXPERIMENTAL)', 'Michele-M-Media/HYPERHEN',
        'HYPERHEN_V0_9_5', 'HyperHEN-v0.9.5.elf', 'dbdecc6187bd43a1f3e84c47874c50c8546673accc969918340c7522a3bb299e',
        '2026-11-03', 'HEN / AIO'),
    'davinci-core': ('DaVinci Core (EXPERIMENTAL)', 'B4ckd0orl/davinci-core',
        'v1.0.0', 'Davinci-Core-v1.0.elf', 'af874418fefbde9ba7269566e05f71309c7d6273511a07f57eac11a1a174fa99',
        '2026-11-21', 'HEN / AIO'),
    'gtavi-fps-unlocker': ('GTA VI FPS Unlocker (HSgod)', 'HSgod/ps5-fpsunlocker-gta6',
        'v1.13', 'GTAVI.UnlockFPS_v1.13.elf', 'fd62a56fb170b071a97f93f1c39023b53647d791e5b14769ef674b98d217afe4',
        '2026-11-26', 'JUEGOS / COMPATIBILIDAD'),
    'elfldr': ('elfldr (cargador de payloads)', 'ps5-payload-dev/elfldr',
        'v0.28', 'elfldr-ps5.elf', '66968bae6159d8fb06125fcd43fb99cf64d6bfdf730c70f37a6f5d056ff63458',
        '2026-11-19', 'SISTEMA'),
    'kstuff-lite': ('KStuff Lite (EchoStretch)', 'EchoStretch/kstuff-lite',
        'v1.11', 'kstuff.elf', 'ab9a6cb4d3b1daf139d4d646e402b1cf569071acd64599c936d7a3a6164dc779',
        '2026-09-20', 'ESENCIALES'),
    'kstuff-lite-110': ('KStuff Lite 1.10 (alternativa)', 'EchoStretch/kstuff-lite',
        'v1.10', 'kstuff.elf', '82cbb1e70f8a562317d6b65269cf6aa0d7d94e22df4f1ac89a260ca0ec261252',
        '2026-08-12', 'ESENCIALES'),
    'shadowmountplus': ('ShadowMountPlus', 'drakmor/ShadowMountPlus',
        '1.7beta12', 'shadowmountplus.elf', '8755172ec9bef1bff5453ea75606e0caf7c41b5963f94f5a1087e7e8c6d9b1bd',
        '2026-11-08', 'ESENCIALES'),
    'kraken-mount': ('Kraken Mount', 'quer3q/kraken-mount',
        'v0.4.0', 'kraken-mount.elf', '6c778613b796039230f6690a16e4c04a76069a6b7b6c8030e292f54e904cc401',
        '2026-11-25', 'JUEGOS / COMPATIBILIDAD'),
}
# 1.15 Test3: el ELF aportado por el usuario coincide byte a byte (SHA-256)
# con el hash documentado por Wamphyre. No es una release oficial de Drakmor.
# Se conserva como entrada experimental separada, nunca como sustituto de Lite.
# El nombre stable del binario no acredita estabilidad. Test8 se verifica por separado.
EXPERIMENTAL = {
    'id': 'kstuff-dr-experimental', 'icon_key': 'kstuff-dr-experimental',
    'name': 'KStuff 1.15 DR Test3 (EXPERIMENTAL)',
    'filename': 'kstuff-1.15-dr-test3-stable.elf',
    'version': '1.15-dr-test3-stable', 'category': 'DESARROLLO / AVANZADO',
    'url': 'https://raw.githubusercontent.com/Wamphyre/wamphyre-autoloader/b1f1f286ad468efa3d30d7c83b158e30aa02fe61/payloads/default/kstuff-1.15-dr-test3-stable.elf',
    'source_direct': 'https://raw.githubusercontent.com/Wamphyre/wamphyre-autoloader/b1f1f286ad468efa3d30d7c83b158e30aa02fe61/payloads/default/kstuff-1.15-dr-test3-stable.elf',
    'source': 'https://github.com/Wamphyre/wamphyre-autoloader/blob/b1f1f286ad468efa3d30d7c83b158e30aa02fe61/payloads/default/kstuff-VENDOR.md',
    'checksum': '6c3758c2cc84e3aa7e3c41952371fd04e641647d46d03f8d4bea2ab77c16ecf5',
    'last_update': '2026-11-26',
}

# Fuente comunitaria fijada al commit comprobado en GitHub; no es una release
# oficial de Drakmor. La entrada se incorpora únicamente tras comprobar bytes.
TEST8 = {
    'id': 'kstuff-dr-test8-rest', 'icon_key': 'kstuff-dr-test8-rest',
    'name': 'KStuff 1.13 DR Test8 REST (EXPERIMENTAL)',
    'filename': 'kstuff1.13-fpkg-dr-test8-rest.elf',
    'version': '1.13-fpkg-dr-test8-rest', 'category': 'DESARROLLO / AVANZADO',
    'url': 'https://raw.githubusercontent.com/cacharrearconjuan/mis-payloads-ps5/089b89bf767bc27eed81f4a01fdb995ebc246e9d/hosted/kstuff_fpkg/kstuff1.13-fpkg-dr-test8-rest.elf',
    'source': 'https://github.com/cacharrearconjuan/mis-payloads-ps5/tree/089b89bf767bc27eed81f4a01fdb995ebc246e9d/hosted/kstuff_fpkg',
    'checksum': '127332652374157b8ee0f5eb1128976f9055b88df5da89c0c54183e9c326fc7f',
    'last_update': '2026-11-04',
}
TEST8['source_direct'] = TEST8['url']
# Forgejo: sólo repositorios y nombres de activos explícitamente autorizados.
FORGEJO = {'garlic-savemgr': ('earthonion/garlic-savemgr', 'garlic-savemgr.elf'),
           'np-fake-signin': ('earthonion/np-fake-signin', 'np-fake-signin-ps5.elf')}
# Hash de Garlic publicado por Juan (no es digest del autor). Verificar bytes
# del origen oficial antes de migrar. No inventar hash para NP Fake Signin.
FORGEJO_CROSSCHECK = {('garlic-savemgr', 'v2.0'): '805902a1ef3d54854850518b11602e0ab973192e0338fc30b28a3a9e4aae5be6'}

def read_public(url, limit):
    req = urllib.request.Request(url, headers={'User-Agent':'HiddenKernelLab-PLM/2026-11-26'})
    with urllib.request.urlopen(req, timeout=15) as response:
        if urlsplit(response.geturl()).scheme != 'https':
            raise ValueError('Redirección no HTTPS')
        data = response.read(limit+1)
    if len(data) > limit:
        raise ValueError('Descarga supera el límite')
    return data

def verified_elf(url, expected):
    import hashlib
    if not SHA.fullmatch(expected):
        raise ValueError('SHA-256 ausente o inválido')
    data = read_public(url, 32*1024*1024)
    if len(data) < 64 or data[:6] != b'\x7fELF\x02\x01':
        raise ValueError('El archivo no es un ELF 64-bit little endian')
    if hashlib.sha256(data).hexdigest() != expected:
        raise ValueError('SHA-256 no coincide')

def approved_garlic_release(item):
    tag = 'v2.0.2'
    if item.get('id') != 'garlic-savemgr' or not newer(tag, item.get('version')):
        return item
    origin = 'https://github.com/earthonion/garlic-savemgr/releases'
    asset = 'garlic-savemgr.elf'
    digest = 'b1d8c2b4f8f3f97273a774e4efeda32273ede6217de1be171c816224b98ac277'
    url = f'{origin}/download/{tag}/{asset}'
    try:
        verified_elf(url, digest)
        print(f'ACTUALIZADO garlic-savemgr: {item["version"]} -> {tag} (ELF y SHA-256 comprobados)')
        return dict(item, version=tag, filename=asset, url=url, source_direct=url,
                    source=origin, checksum=digest, last_update='2026-11-27')
    except (OSError, ValueError, TypeError, KeyError) as exc:
        print(f'AVISO garlic-savemgr {tag}: {exc}; se mantiene la comprobación Forgejo')
        return item

def forgejo_refresh(item, cache):
    approved = approved_garlic_release(item)
    if approved is not item:
        return approved
    ident = item['id']; repo, asset_name = FORGEJO[ident]
    origin = f'https://git.etawen.dev/{repo}'
    try:
        if repo not in cache:
            try:
                result = json.loads(read_public(f'https://git.etawen.dev/api/v1/repos/{repo}/releases?limit=15', 2*1024*1024))
                if not isinstance(result, list):
                    raise ValueError('Respuesta Forgejo no es una lista')
                cache[repo] = result
            except (OSError, ValueError) as exc:
                print(f'AVISO {repo}: API no accesible: {exc}; sólo comprobar pins conocidos')
                cache[repo] = []
        options = []
        for rel in cache[repo]:
            tag = str(rel.get('tag_name','')); key = version_key(tag)
            if (not TAG.fullmatch(tag) or not key or key[4] != 3 or rel.get('draft') or rel.get('prerelease')
                    or not newer(tag, item.get('version'))):
                continue
            assets = rel.get('assets', [])
            url = f'{origin}/releases/download/{tag}/{asset_name}'
            matches = [a for a in assets if a.get('name') == asset_name and a.get('browser_download_url') == url]
            if len(matches) != 1:
                continue
            digest = str(matches[0].get('digest','')).removeprefix('sha256:').lower()
            if not SHA.fullmatch(digest):
                # Un checksum del propio release es preferible al catálogo de terceros.
                for manifest in assets:
                    n = str(manifest.get('name',''))
                    if n.lower() not in {'sha256sums','sha256sums.txt',asset_name.lower()+'.sha256'}:
                        continue
                    mu = f'{origin}/releases/download/{tag}/{n}'
                    if manifest.get('browser_download_url') != mu:
                        continue
                    raw = read_public(mu, 128*1024).decode('utf-8')
                    found = [m[1].lower() for line in raw.splitlines()
                             if (m := re.fullmatch(r'([0-9a-fA-F]{64})\s+\*?'+re.escape(asset_name),line.strip()))]
                    if len(found) == 1:
                        digest = found[0]; break
                    if n.lower()==asset_name.lower()+'.sha256' and SHA.fullmatch(raw.strip().lower()):
                        digest=raw.strip().lower(); break
            if not SHA.fullmatch(digest):
                digest = FORGEJO_CROSSCHECK.get((ident, tag), '')
            if not SHA.fullmatch(digest):
                print(f'REVISAR {ident} {tag}: sin SHA-256 de referencia; no publicar')
                continue
            day = str(rel.get('published_at') or rel.get('created_at') or '')[:10]
            if not re.fullmatch(r'\d{4}-\d{2}-\d{2}',day):
                continue
            options.append((key,tag,day,url,digest))
        if not options:
            # Garlic v2.0 dispone de URL y hash concretos publicados por Juan,
            # incluso si Forgejo no enumera esa release en su primera página.
            if ident == 'garlic-savemgr' and newer('v2.0', item.get('version')):
                tag='v2.0'; digest=FORGEJO_CROSSCHECK[(ident,tag)]
                options.append((version_key(tag),tag,'2026-11-20',f'{origin}/releases/download/{tag}/{asset_name}',digest))
            else:
                return item
        _, tag, day, url, digest = max(options,key=lambda x:x[0])
        verified_elf(url,digest)
        print(f'ACTUALIZADO {ident}: {item["version"]} -> {tag} (ELF y SHA-256 comprobados)')
        return dict(item,version=tag,filename=asset_name,url=url,source_direct=url,
                    source=origin+'/releases',checksum=digest,last_update=day)
    except (OSError, ValueError, TypeError, KeyError) as exc:
        print(f'AVISO {ident}: Forgejo no verificable: {exc}; se conserva la versión actual')
        return item

def refresh_own_installer(item, cache):
    # No publicar automáticamente builds nuevas sin haber autorizado el tag.
    repo='hiddenkernellab/PLDMGR-install-update'; tag='v0.2.0-beta'
    if item.get('version') not in {'v0.1.1-beta', 'v0.2.0-beta'} or item.get('version') == tag:
        return item
    try:
        if repo not in cache: cache[repo]=release_json(repo)
        rels=[r for r in cache[repo] if r.get('tag_name')==tag and not r.get('draft')]
        if len(rels)!=1: return item
        rel=rels[0]; name='HK-PLDMGR-Install-Update.elf'
        url=f'https://github.com/{repo}/releases/download/{tag}/{name}'
        assets=[a for a in rel.get('assets',[]) if a.get('name')==name and a.get('browser_download_url')==url and a.get('state')=='uploaded' and a.get('size',0)>0]
        if len(assets)!=1: return item
        digest=str(assets[0].get('digest',''))
        day=str(rel.get('published_at') or '')[:10]
        if not digest.startswith('sha256:') or not SHA.fullmatch(digest[7:]) or not re.fullmatch(r'\d{4}-\d{2}-\d{2}',day): return item
        verified_elf(url,digest[7:])
        return dict(item,version=tag,filename=name,url=url,source_direct=url,checksum=digest[7:],last_update=day)
    except (OSError,ValueError,KeyError,TypeError) as exc:
        print(f'AVISO instalador propio: {exc}; se conserva la versión anterior')
        return item

# Fuentes de revisión manual:
# https://github.com/drakmor/kstuff-lite/releases
# https://github.com/Wamphyre/wamphyre-autoloader/blob/b1f1f286ad468efa3d30d7c83b158e30aa02fe61/payloads/default/kstuff-VENDOR.md
# https://github.com/itsPLK/ps5-payloads-mirror/blob/main/payloads.json

# El aviso antiguo se acumulaba porque el patrón del actualizador anterior
# no coincidía con el texto que él mismo añadía.
OLD_NOTICE = re.compile(r'\s*AVISO: version \S+ (?:nueva detectada y SHA-256 verificado; consultar los cambios del desarrollador antes de autocargar\.|detectada automaticamente; revisar cambios upstream\.)', re.I)
NOTICE = 'Consultar las notas de la version actual antes de autocargar.'

def version_key(value):
    """Sólo para series convencionales; beta8 < beta12 < estable 1.7."""
    s = str(value).strip().lower()
    hyper = re.fullmatch(r'hyperhen_v(\d+(?:_\d+){1,3})', s)
    if hyper:
        s = 'v' + hyper[1].replace('_', '.')
    m = re.fullmatch(r'v?\.?(\d+(?:\.\d+){0,3})(?:[-.]?(alpha|beta|rc)(\d+))?', s)
    if not m:
        return None
    core = tuple((list(map(int, m[1].split('.'))) + [0]*4)[:4])
    return core + ({'alpha': 0, 'beta': 1, 'rc': 2, None: 3}[m[2]], int(m[3] or 0))

def newer(a, b):
    x, y = version_key(a), version_key(b)
    return x is not None and y is not None and x > y

def pin_entry(ident, spec, old=None):
    name, repo, tag, asset, digest, date, category = spec
    url = f'https://github.com/{repo}/releases/download/{tag}/{asset}'
    out = dict(old or {})
    # Versionar el nombre local de las alternativas KStuff para que no colisionen.
    filename = f'kstuff-lite-{tag.lstrip("v")}.elf' if ident.startswith('kstuff-lite') else asset
    out.update(id=ident, icon_key=out.get('icon_key') or ident, name=name,
               version=tag, filename=filename, url=url, source_direct=url,
               source=f'https://github.com/{repo}/releases', checksum=digest,
               last_update=date, category=category)
    return out

def release_json(repo):
    headers = {'Accept': 'application/vnd.github+json', 'User-Agent': 'HiddenKernelLab-PLM/2026-11-26',
               'X-GitHub-Api-Version': '2022-11-28'}
    token = os.getenv('GITHUB_TOKEN', '').strip()
    if token:
        headers['Authorization'] = 'Bearer ' + token
    req = urllib.request.Request(f'https://api.github.com/repos/{repo}/releases?per_page=10', headers=headers)
    with urllib.request.urlopen(req, timeout=9) as response:
        result = json.load(response)
    if not isinstance(result, list):
        raise ValueError('Respuesta inesperada de GitHub')
    return result

def candidate_names(item, tag):
    oldurl = str(item.get('url', ''))
    name = urlsplit(oldurl).path.rsplit('/', 1)[-1]
    oldtag = str(item.get('version', ''))
    if '/releases/download/' in oldurl:
        oldtag = oldurl.split('/releases/download/', 1)[1].split('/', 1)[0]
    names = {name}
    for old, new in ((oldtag, tag), (oldtag.lstrip('v'), tag.lstrip('v'))):
        if old and old in name:
            names.add(name.replace(old, new, 1))
    special = {'payload-manager': f'pldmgr_{tag}.elf', 'ps5upload': f'ps5upload-{tag.lstrip("v")}.elf',
               'patchdl': f'patchdl_{tag.lstrip("v")}.elf', 'shadowmountplus': 'shadowmountplus.elf',
               'kstuff-lite': 'kstuff.elf', 'kraken-mount': 'kraken-mount.elf'}
    if item['id'] == 'hyperhen':
        match = re.fullmatch(r'HYPERHEN_V(\d+(?:_\d+){1,3})', tag)
        return {'HyperHEN-v' + match[1].replace('_', '.') + '.elf'} if match else set()
    if item['id'] == 'davinci-core':
        parts = tag.lstrip('v').split('.')
        if len(parts) == 3 and parts[-1] == '0':
            names.add('Davinci-Core-v' + '.'.join(parts[:2]) + '.elf')
        names.add('Davinci-Core-' + tag + '.elf')
    if item['id'] in special:
        names.add(special[item['id']])
    return {n for n in names if n.lower().endswith('.elf')}

def refresh(item, cache):
    ident = item['id']
    if ident in FORGEJO:
        return forgejo_refresh(item, cache)
    if ident == 'pldmgr-install-update':
        return refresh_own_installer(item, cache)
    # KStuff se revisa manualmente por compatibilidad: no promocionar una
    # beta nueva automáticamente aunque GitHub la etiquete como estable.
    if ident in MANUAL or ident == 'kstuff-lite':
        return item
    m = REPO.fullmatch(str(item.get('source', '')))
    if not m:
        return item
    repo = m[1]
    oldurl = str(item.get('url', ''))
    # Un espejo no se convierte genéricamente en otro binario. ShadowMount
    # ya se migra al origen oficial mediante su pin; otras excepciones se conservan.
    if not oldurl.startswith(f'https://github.com/{repo}/releases/download/'):
        return item
    if repo not in cache:
        try:
            cache[repo] = release_json(repo)
        except (OSError, ValueError) as exc:
            print(f'AVISO: {repo}: {exc}; se conserva la versión actual')
            cache[repo] = []
    choices = []
    for rel in cache[repo]:
        tag = str(rel.get('tag_name', ''))
        if not TAG.fullmatch(tag) or rel.get('draft') or not newer(tag, item.get('version')):
            continue
        key = version_key(tag)
        if key is None:
            continue
        # Excepciones de betas oficiales: ShadowMountPlus y OnionHEN.
        # La publicación no implica estabilidad.
        if ident == 'shadowmountplus':
            if key[4] == 0:
                continue
        elif ident == 'onionhen':
            # Excepción aprobada: releases oficiales estables y betas numeradas; nunca nightly/alpha/RC.
            if repo.lower() != 'aydencharles/onionhen' or not re.fullmatch(r'v\d+\.\d+\.\d+(?:-beta[1-9]\d*)?', tag):
                continue
            if key[4] == 3 and rel.get('prerelease'):
                continue
        elif rel.get('prerelease') or key[4] != 3:
            continue
        names = {'OnionHEN.elf'} if ident == 'onionhen' else candidate_names(item, tag)
        matches = []
        for asset in rel.get('assets', []):
            name = str(asset.get('name', ''))
            digest = str(asset.get('digest', ''))
            url = str(asset.get('browser_download_url', ''))
            if (name in names and asset.get('state') == 'uploaded' and asset.get('size', 0) > 0
                    and digest.startswith('sha256:') and SHA.fullmatch(digest[7:])
                    and url == f'https://github.com/{repo}/releases/download/{tag}/{name}'):
                matches.append((name, digest[7:], url))
        if len(matches) == 1:
            date = str(rel.get('published_at') or '')[:10]
            if re.fullmatch(r'\d{4}-\d{2}-\d{2}', date):
                choices.append((key, tag, date, matches[0]))
    if not choices:
        return item
    _, tag, date, (name, digest, url) = max(choices, key=lambda x: x[0])
    if ident == 'onionhen':
        try:
            verified_elf(url, digest)
        except (OSError, ValueError) as exc:
            print(f'AVISO OnionHEN {tag}: ELF no verificado; se conserva la versión actual: {exc}')
            return item
        print(f'OnionHEN {tag}: ELF y SHA-256 comprobados')
    out = dict(item, version=tag, filename=name, url=url, source_direct=url,
               checksum=digest, last_update=date)
    if NOTICE not in str(out.get('description', '')):
        out['description'] = str(out.get('description', '')).strip() + ' ' + NOTICE
    print(f'ACTUALIZADO {ident}: {item["version"]} -> {tag} (digest publicado por GitHub)')
    return out

def clean_description(item):
    ident, version = item['id'], str(item.get('version', ''))
    d = OLD_NOTICE.sub('', str(item.get('description', ''))).strip()
    if ident == 'hyperhen':
        d = ('EXPERIMENTAL, NO AUTOCARGAR. HEN/AIO con HyperCore, Toolbox, automontaje, HyperDPI y HyperDeck. '
             'v0.9.5 integra ShadowMountPlus 1.7 beta11 y declara 67 perfiles exactos, no todos probados. '
             'Requiere jailbreak y elfldr; 9.40, 12.70, 13.00, 13.20 y 13.60 requieren Bypervisor específico '
             'y su secuencia de reposo/reanudación según documentación oficial. 11.60-12.60: perfiles exactos sin PPR; '
             '13.40/13.42: modo Lite restringido. No combinar con otros HEN, KStuff ni montadores independientes. '
             'Desactivar Hyper (asistente IA) antes de juegos exigentes; consumo de RAM y latencia experimental. '
             'Revisar notas de cada release y firmware; sin prueba propia en PS5.')
    elif ident == 'davinci-core':
        d = ('EXPERIMENTAL, NO AUTOCARGAR. AIO con motor nativo de FPKG de depuración compatibles, '
             'biblioteca, montajes, instalador desde USB/disco externo y panel web 8097. '
             'v1.0.0 integra y arranca KStuff Lite 1.11 y ShadowMountPlus 1.7beta10. '
             'Requiere jailbreak y elfldr; no cargar junto a KStuff, ShadowMountPlus, Kraken u otro HEN/montador equivalente. '
             'Comenzar en sesión limpia. No garantiza compatibilidad universal de firmware, firmas ni juegos. '
             'No admite de forma general PKG comerciales cifrados ni fusión de actualizaciones/DLC. '
             'No se ha probado en nuestra PS5. Revisar notas de cada nueva versión antes de usar.')
    elif ident == 'gtavi-fps-unlocker':
        d = ('EXPERIMENTAL: parche en memoria de GTA VI de HSgod. '
             'v1.13 documenta PPSA01547, PPSA29660 y PPSA38500, juego v01.002.001. '
             'Configura objetivo de 30-120 FPS y resolución interna (25-100%; 0 original), '
             'corrige delta-time y ofrece modo daemon opcional. No garantiza 60 FPS constantes. '
             'Usar antes de iniciar el juego, con daemon=0 y reflexiones RT activadas inicialmente. '
             'Desactivar RT es experimental y puede producir errores visuales. '
             'No autocargar ni combinar con otros parches FPS del mismo juego. '
             'Verificar versión del juego, compatibilidad y notas de cada release; sin prueba propia en PS5.')
    elif ident == 'elfldr':
        d = ('Cargador ELF oficial de ps5-payload-dev (puerto 9021). No es necesario si ya está activo. No relanzar ni autocargar sin comprobar la configuración.')
    elif ident == 'kstuff-dr-test8-rest':
        d = ('EXPERIMENTAL, NO AUTOCARGAR. Copia comunitaria de Juan fijada por commit y contrastada con su SHA-256. Compatibilidad hasta 11.60 según el catálogo de Juan; no verificada en consola. No duplicar KStuff ni mezclar con un HEN que lo incluya; detener pruebas si hay KP. No es una release oficial de Drakmor.')
    elif ident == 'garlic-savemgr':
        d = ('Gestor de partidas guardadas con interfaz web. Fuente oficial del autor (Forgejo o GitHub); hacer copia de seguridad antes de modificar o restaurar partidas. Consultar notas de la versión actual.')
    elif ident == 'np-fake-signin':
        d = ('Simula localmente el estado de inicio de sesión para una cuenta activada offline; no conecta realmente a PSN. Proyecto trasladado a Forgejo: https://git.etawen.dev/earthonion/np-fake-signin/. Reinicio necesario según documentación del autor; usar sólo si se necesita. No autocargar.')
    elif ident == 'pldmgr-install-update':
        d = ('Instalador experimental propio de Payload Manager. La v0.1.1-beta puede sustituir autoload.txt: guardar copia antes de usar.' if version == 'v0.1.1-beta' else 'Instalador propio de Payload Manager: SHA-256 oficial, conserva autoload y diagnostica errores de conexión. Beta pendiente de validación física; no autocargar.')
    elif ident == 'kstuff-ng':
        item['name'] = f'KStuff-NG {version} EXPERIMENTAL'
        if version != 'v1.05' and 'Release oficial de EchoStretch.' in d:
            d = ('KStuff-NG de EchoStretch. Consultar notas oficiales de la versión actual y compatibilidad. '
                 'Sin prueba física propia. No combinar con otro KStuff o HEN que lo incluya. NO AUTOCARGAR.')
    elif ident == 'kstuff-lite':
        d = ('KStuff Lite de EchoStretch. v1.11: firmware 1.00-13.60 declarado por el autor; '
             'no equivale a compatibilidad universal de aplicaciones. BETA. '
             'No ejecutar dos versiones de KStuff ni combinar con un HEN que ya lo cargue. '
             'Para diagnosticar fallos, probar por separado en una sesión limpia, sin autoload. '
             'No sustituye a un gestor de montaje. Rama Drakmor 1.15 Test3 NO recomendada: '
             'reportes de kernel panic y corrupción de almacenamiento; sin validación propia.')
    elif ident == 'kstuff-lite-110':
        d = ('Alternativa oficial anterior de EchoStretch; v1.10 Beta, firmware 3.00-12.70 '
             'declarado por el autor. Sólo alternativa de diagnóstico si 1.11 resulta inestable. '
             'No garantiza compatibilidad de aplicaciones. No ejecutar junto a otro KStuff '
             'ni a un HEN que lo incorpore. No autocargar sin prueba.')
    elif ident == 'kstuff-dr-experimental':
        d = ('EXPERIMENTAL, NO AUTOCARGAR. Binario de pruebas de Drakmor distribuido fuera de sus releases; '
             'copia de Wamphyre fijada por commit. SHA-256 coincidente con el ELF aportado por el usuario. '
             'El nombre stable no implica estabilidad. Reportes de KP en FW 12.20 y de corrupción '
             'de almacenamiento; no recomendado para uso habitual. No duplicar KStuff ni usar junto '
             'con un HEN que ya lo cargue. Para diagnóstico, aislar otros payloads y gestores de montaje; '
             'no está demostrada una incompatibilidad universal con ShadowMountPlus o Kraken. '
             'Detener las pruebas si aparece KP. No sustituye a un gestor de montaje. '
             'Compatibilidad y autenticidad del autor no verificadas de forma independiente.')
    elif ident == 'shadowmountplus':
        d = (f'ShadowMountPlus {version}, gestor de montaje y biblioteca para PS5. '
             'Desde 1.7beta12: migración de configuración a v2, perfiles separados, '
             'recuperación de montaje y mejoras de escaneo y M.2. '
             'Fuente oficial de Drakmor. Beta: no confundir publicación con estabilidad. '
             'No ejecutar a la vez que Kraken Mount u otro gestor equivalente sin validación. '
             'No se ha demostrado incompatibilidad universal con KStuff; si hay KP, '
             'evitar repetir pruebas y no activar autoload. API LAN: sólo red de confianza. '
             'Hacer copia de seguridad antes de cambiar de versión.')
    elif ident == 'kraken-mount':
        d = (f'Kraken Mount {version}, gestor de biblioteca y montaje. Desde v0.4.0: '
             'biblioteca de aplicaciones instaladas, mejoras de interfaz y gestión de compatibilidad. '
             'No ejecutar simultáneamente con ShadowMountPlus u otro gestor equivalente '
             'sin validación. Requiere entorno homebrew y elfldr. No autocargar sin prueba. '
             'EN VIGILANCIA: no autocargar; revisar estabilidad, compatibilidad y aceptación comunitaria antes de recomendar.')
    elif ident == 'onionhen':
        key = version_key(version)
        if key and key[:4] >= (1, 0, 0, 0):
            d = (f'OnionHEN {version}: Toolbox, overlay y servicios. '
                 + ('BETA. NO AUTOCARGAR. ' if key[4] != 3 else 'No autocargar sin validación. ')
                 + 'Desde v1.0 no incluye KStuff; consultar requisitos oficiales. '
                 'Plugins antiguos incompatibles con v1.0; consultar las versiones compatibles. '
                 'No combinar con otros HEN o inyectores de atajos ni relanzar en la misma sesión. '
                 'Verificar firmware y estabilidad; sin prueba física propia.')
        else:
            d = ('OnionHEN: HEN con Toolbox, overlay y servicios. La v0.9.0 incorpora KStuff Lite '
                 '1.11 y declara compatibilidad ampliada hasta 13.60. No cargar otro KStuff '
                 'si el integrado está activo. No combinar con otros HEN o inyectores de atajos. '
                 'No relanzar en la misma sesión. Verificar compatibilidad de la versión actual.')
    elif ident == 'np-fake-signin':
        d = ('Simula localmente el estado de sesión de PSN para el usuario activo; '
             'requiere una cuenta previamente activada offline y modifica datos locales. '
             'No inicia sesión real en PSN ni sustituye la activación. No autocargar. '
             'El repositorio GitHub fue archivado por traslado del proyecto a Forgejo '
             '(https://git.etawen.dev/earthonion/np-fake-signin/). '
             'Se conserva el ELF anterior hasta verificar la integridad de una versión posterior. '
             'No es necesario para todas las aplicaciones; usar sólo si se necesita.')
    elif ident == 'ps5-webkit-autoloader':
        d = ('Autoloader WebKit oficial de itsPLK; consultar los firmwares y exploits admitidos '
             'por la release actual. No trasladar automáticamente compatibilidad de ramas '
             'anteriores ni autocargar payloads experimentales.')
    elif ident == 'payload-manager':
        d = ('Gestor oficial de payloads con tienda, búsqueda, detalles, favoritos y autoload. '
             'Distinto de HK-PLDMGR-Install-Update. Revisar la configuración de autoload '
             'local al cambiar de versión; actualizar el catálogo no elimina archivos instalados.')
    elif ident == 'ps5-library':
        d = ('Biblioteca y gestor de descargas/descompresión para PS5. Las notas de v0.7.32 '
             'documentaban resolución DNS alternativa (puede eludir bloqueos DNS intencionados) '
             'y modo reposo sólo con SSD interno, no USB/exFAT. En el catálogo anterior '
             'requería KStuff y ShadowMountPlus; verificar dependencias actuales. '
             'No confundir con el agente de rdiol12.')
    elif ident == 'hearbridge':
        d = ('Puente de audio PS5 a auriculares Bluetooth A2DP, panel web y perfiles. '
             'Compatible con adaptadores USB Realtek RTL8761BU y CSR8510; preferir adaptador separado para evitar conflictos con DualSense. Posibles conflictos de reconexión y cortes de audio con Bluetooth interno; no autocargar '
             'hasta confirmar estabilidad. Alternativa a FGG PlayPods.')
    elif ident == 'fbneo-ps5':
        d = ('Emulador arcade nativo PS5. Desde v1.9, ID PPSA99924; conserva datos en '
             '/data/fbneo. Si existe el antiguo PPSA99012, identificarlo antes de borrar. '
             'El catálogo anterior requiere elfldr y ShadowMountPlus; verificar dependencias '
             'y compatibilidad de la release actual.')
    elif ident == 'genesis-plus-gx-ps5':
        d = ('Emulador nativo Mega Drive, Sega CD, Master System y Game Gear. '
             'Incluye instalador y helper. El catálogo anterior requiere KStuff y ShadowMountPlus; '
             'verificar dependencias actuales. No autocargar sin prueba.')
    elif ident == 'ps5upload':
        d = ('Servidor de transferencias y gestión remota: reanudación, extracción RAR '
             'y gestión de payloads. Usar versiones compatibles de cliente y helper. '
             'Desde v7.0.34 corrige problemas de mayúsculas/minúsculas; desde v7.1.13 '
             'incluye envío de ELF con confirmación explícita y mejoras SMB. Revisar cambios upstream.')
    elif ident == 'ps5-dump-forge':
        d = ('Gestor de archivos e imágenes para copias de seguridad propias en PS5. '
             'Ediciones o conversiones pueden ser irreversibles; verificar respaldos '
             'y espacio libre. No autocargar.')
    else:
        # No eliminar advertencias de seguridad ni inventar changelogs.
        # Eliminar sólo el aviso automático repetitivo, conservando el resto.
        d = re.sub(r'(?:\s*' + re.escape(NOTICE) + r')+', '', d).strip()
        if OLD_NOTICE.search(str(item.get('description', ''))) or NOTICE in str(item.get('description', '')):
            d = (d + ' ' + NOTICE).strip()
    item['description'] = d

def icon_fallback():
    svg = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 128 128"><rect width="128" height="128" rx="22" fill="#253d68"/><rect x="31" y="31" width="66" height="66" rx="10" fill="none" stroke="white" stroke-width="6"/><path d="M49 64h30M64 49v30" stroke="white" stroke-width="7" stroke-linecap="round"/></svg>'
    return 'data:image/svg+xml;base64,' + base64.b64encode(svg.encode()).decode()

def validate(catalog, icons):
    items = catalog.get('payloads')
    if not isinstance(items, list) or not items:
        raise ValueError('Catálogo vacío')
    ids, keys = set(), set()
    for x in items:
        ident, key = x.get('id'), x.get('icon_key')
        if not isinstance(ident, str) or not ident or ident in ids:
            raise ValueError(f'ID inválido/duplicado: {ident}')
        if not isinstance(key, str) or not key or key in keys:
            raise ValueError(f'icon_key inválido/duplicado: {key}')
        ids.add(ident); keys.add(key)
        if x.get('category') not in CATEGORIES or not SHA.fullmatch(str(x.get('checksum', ''))):
            raise ValueError(f'Categoría o SHA-256 inválidos: {ident}')
        for field in ('url', 'source_direct'):
            u = urlsplit(str(x.get(field, '')))
            if u.scheme != 'https' or not u.hostname or u.username or u.password:
                raise ValueError(f'URL inválida: {ident}/{field}')
        if not x.get('name') or not x.get('filename') or not x.get('version'):
            raise ValueError(f'Metadatos incompletos: {ident}')
        if key not in icons['icons']:
            raise ValueError(f'Icono ausente: {ident}')
    required = {'nanodns', 'ftpsrv', 'hiddenkernel-4stores', 'np-fake-signin', *PINS, EXPERIMENTAL['id']} - RETIRED
    if not required.issubset(ids) or any(is_retired(x) for x in items):
        raise ValueError(f'Entradas esenciales ausentes o retiradas presentes: {required-ids}')
    if len(json.dumps(icons, ensure_ascii=False).encode()) > 4*1024*1024:
        raise ValueError('icons.json supera 4 MiB')

# HKL VI-PATCH — integración 2026-11-28
# Sólo releases oficiales; comprobar los bytes antes de registrar el ELF.
def refresh_vi_patch(item, cache):
    import hashlib
    ident = 'vi-patch'
    repo = 'ZiZc3/VI-Patch'
    asset_name = 'vi-patch.elf'
    origin = f'https://github.com/{repo}/releases'
    try:
        if repo not in cache:
            cache[repo] = release_json(repo)
        options = []
        for rel in cache[repo]:
            tag = str(rel.get('tag_name', ''))
            key = version_key(tag)
            if (not TAG.fullmatch(tag) or not key or key[4] != 3
                    or rel.get('draft') or rel.get('prerelease')
                    or not (tag == 'v1.5' or newer(tag, 'v1.5'))
                    or (item is not None and not newer(tag, item.get('version')))):
                continue
            url = f'{origin}/download/{tag}/{asset_name}'
            matches = [a for a in rel.get('assets', [])
                       if a.get('name') == asset_name
                       and a.get('state') == 'uploaded'
                       and 64 <= a.get('size', 0) <= 32*1024*1024
                       and a.get('browser_download_url') == url]
            if len(matches) != 1:
                continue
            a = matches[0]
            digest = str(a.get('digest', ''))
            if not digest.startswith('sha256:') or not SHA.fullmatch(digest[7:]):
                print(f'AVISO VI-Patch {tag}: digest oficial no disponible; no se registra')
                continue
            published = str(rel.get('published_at') or '')[:10]
            date.fromisoformat(published)
            options.append((key, tag, published, digest[7:], url, a['size']))
        for _, tag, published, expected, url, size in sorted(options, reverse=True):
            try:
                data = read_public(url, 32*1024*1024)
                if (len(data) != size or len(data) < 64
                        or data[:6] != b'\x7fELF\x02\x01'
                        or int.from_bytes(data[18:20], 'little') != 62
                        or hashlib.sha256(data).hexdigest() != expected):
                    raise ValueError('ELF x86-64, tamaño o SHA-256 no coinciden')
            except (OSError, ValueError) as exc:
                print(f'AVISO VI-Patch {tag}: {exc}; no se registra esta release')
                continue
            desc = ('EXPERIMENTAL, NO AUTOCARGAR. Parches de GTA VI de ZiZc3. '
                    'v1.5 documenta 40/60 FPS, 1080p, primera persona, clima y correcciones gráficas; '
                    'PPSA38500, juego 01.002.001. Para 40 FPS requiere salida a 120 Hz. '
                    'No garantiza FPS constantes. No combinar con XML de VI-Patch, HSgod ni '
                    'otros parches equivalentes. Revisar compatibilidad del juego y notas de '
                    'la release instalada. Sin prueba física en PS5.')
            out = dict(item or {})
            out.update(id=ident, icon_key=out.get('icon_key') or ident,
                       name='VI-Patch (GTA VI)', filename=asset_name, version=tag,
                       source=origin, url=url, source_direct=url, checksum=expected,
                       last_update=published, category='TRUCOS / PARTIDAS', description=desc)
            print(f'VI-Patch: {tag} — ELF y SHA-256 comprobados')
            return out
    except (OSError, ValueError, TypeError, KeyError) as exc:
        print(f'AVISO VI-Patch: {exc}; se conserva la versión anterior si existe')
    return item


def transform_base(catalog, icon_data, offline=False, *, refresh_item=None):
    out = copy.deepcopy(catalog); icon_out = copy.deepcopy(icon_data)
    items = out.get('payloads'); images = icon_out.get('icons')
    if not isinstance(items, list) or not items or not isinstance(images, dict):
        raise ValueError('Formato de catálogo o iconos inesperado')
    entries = {}
    for x in items:
        ident = x.get('id')
        if not isinstance(ident, str) or not ident or ident in entries:
            raise ValueError(f'ID vacío o duplicado: {ident}')
        entries[ident] = x
    retired_keys = set(RETIRED)
    for ident in sorted(RETIRED | {i for i, x in entries.items() if is_retired(x)}):
        removed = entries.pop(ident, None)
        if removed is not None:
            retired_keys.add(removed.get('icon_key') or ident)
            print(f'RETIRADO (aprobado): {ident}')
    old = entries.get('kstuff-fpkg')
    old_icon = images.get(old.get('icon_key', 'kstuff-fpkg')) if old else None
    if old and str(old.get('version', '')).lower() in {'1.13-dr-test5', '1.13-fpkg-dr-test5'}:
        # Retirar una build antigua con discrepancia test3/test5 en el espejo.
        # Nuevo ID para evitar que los favoritos/autoload la sustituyan en silencio.
        del entries['kstuff-fpkg']
        print('RETIRADO: KStuff FPKG 1.13 Test5 del catálogo principal')
    # Si alguien añadió manualmente una rama posterior, no sustituirla por otra.
    elif old:
        warning = (' EXPERIMENTAL: no autocargar; no duplicar KStuff. '
                   'No se garantiza compatibilidad ni estabilidad; detener pruebas si hay KP.')
        if warning not in str(old.get('description', '')):
            old['description'] = str(old.get('description', '')).strip() + warning
    for ident, spec in PINS.items():
        if ident in RETIRED:
            continue
        previous = entries.get(ident)
        if previous:
            tag = str(previous.get('version', ''))
            if tag != spec[2] and (newer(tag, spec[2]) or version_key(tag) is None):
                continue  # No retroceder ni reemplazar una rama desconocida.
        entries[ident] = pin_entry(ident, spec, previous)
    # Entrada separada: no reutilizar el ID de un KStuff previamente autocargado.
    exp_id = EXPERIMENTAL['id']
    if exp_id not in RETIRED:
        if exp_id not in entries:
            entries[exp_id] = dict(EXPERIMENTAL)
        elif entries[exp_id].get('version') == EXPERIMENTAL['version']:
            entries[exp_id].update(EXPERIMENTAL)
    if not offline and TEST8['id'] not in RETIRED and TEST8['id'] not in entries:
        try:
            verified_elf(TEST8['url'], TEST8['checksum'])
            entries[TEST8['id']] = dict(TEST8)
            print('AÑADIDO Test8 REST: bytes coinciden con el SHA-256 publicado por Juan')
        except (OSError, ValueError) as exc:
            print(f'AVISO Test8 REST: no se incorpora hasta verificar los bytes: {exc}')
    cache = {}
    if not offline:
        vi = refresh_vi_patch(entries.get('vi-patch'), cache)
        if vi is not None:
            entries['vi-patch'] = vi
    for ident, x in list(entries.items()):
        if not offline and ident != 'vi-patch':
            x = (refresh_item or refresh)(x, cache)
        x.setdefault('icon_key', ident)
        # Migrar únicamente el icono compartido antiguo de la prueba de arranque.
        # Conservar los IDs de ambas aplicaciones y la imagen original de Stores.
        if ident == 'hiddenkernel-boot-test' and x['icon_key'] == 'hiddenkernel-4stores':
            x['icon_key'] = ident
            if images.get('hiddenkernel-4stores') and not images.get(ident):
                images[ident] = images['hiddenkernel-4stores']
        clean_description(x)
        entries[ident] = x
    order = {c:i for i,c in enumerate(CATEGORIES)}
    out['payloads'] = sorted(entries.values(), key=lambda x:(order.get(x.get('category'),999), str(x.get('name','')).casefold()))
    out['icons_url'] = 'icons.json'
    # Preservar iconos existentes; sólo quitar los que correspondan a entradas
    # retiradas, no eliminar metadatos ajenos al catálogo ni imágenes sin identificar.
    for x in out['payloads']:
        key = x['icon_key']
        if not images.get(key):
            images[key] = (old_icon if x['id'].startswith('kstuff-lite') and old_icon else icon_fallback())
    if old and 'kstuff-fpkg' not in entries:
        old_key = old.get('icon_key', 'kstuff-fpkg')
        if not any(x['icon_key'] == old_key for x in out['payloads']):
            images.pop(old_key, None)
    # Sólo retirar iconos de IDs aprobados y que ninguna entrada activa utiliza.
    active_keys = {x['icon_key'] for x in out['payloads']}
    for key in retired_keys - active_keys:
        images.pop(key, None)
    validate(out, icon_out)
    return out, icon_out

def audit_catalog(catalog, today=None):
    """Revisión informativa de antigüedad de la versión catalogada.

    No mide actividad del repositorio ni uso real. Antes de retirar hay que
    comprobar commits, nuevas releases, traslados, dependencias y aprobación.
    Se ejecuta también offline; no altera el catálogo ni los iconos.
    """
    today = today or date.today()
    candidates = []
    for item in catalog['payloads']:
        try:
            age = (today - date.fromisoformat(str(item.get('last_update', ''))[:10])).days
        except ValueError:
            print(f'REVISAR: {item["id"]}: fecha de versión ausente o inválida')
            continue
        if age >= REVIEW_DAYS:
            level = 'CANDIDATO A REVISIÓN' if age >= CANDIDATE_DAYS else 'REVISAR'
            candidates.append((age, item['id'], level, item.get('source', '')))
    print('AUDITORÍA (sólo informativa; ninguna retirada automática):')
    for item in catalog['payloads']:
        if item['id'] in {'kraken-mount', 'ps5-medic', 'ps5-payload-websrv'}:
            print(f'  EN VIGILANCIA: {item["id"]}; revisar estabilidad, compatibilidad y adopción.')
    for age, ident, level, source in sorted(candidates, reverse=True):
        print(f'  {level}: {ident}, {age} días desde versión catalogada; {source}')
    if not candidates:
        print('  Ninguna versión catalogada supera el umbral de revisión.')
    print('  Comprobar actividad real y dependencias; solicitar aprobación antes de retirar.')

def rendered(data):
    return (json.dumps(data, ensure_ascii=False, indent=2) + '\n').encode('utf-8')

def atomic_bytes(path, data):
    with tempfile.NamedTemporaryFile(dir=path.parent, prefix='.'+path.name+'.', delete=False) as f:
        temp = Path(f.name)
        try:
            f.write(data); f.flush(); os.fsync(f.fileno())
        except BaseException:
            temp.unlink(missing_ok=True); raise
    try:
        os.replace(temp, path)
    finally:
        temp.unlink(missing_ok=True)

# Extensiones existentes (sin modificar su lógica específica).
REPO_URL = 'https://raw.githubusercontent.com/hiddenkernellab/PLM-Repository/main/'
PREF_REPO = 'X1NONs/PrefBar'
FAN_REPO = 'drakmor/fan_target'
WEB_REPO = 'firmanjml/gta6-web-menu'
CHRONIC_REPO = 'StonedModder/ChronicInjector'
NEW_IDS = {'gta6-web-menu', 'chronicinjector'}
FAN_TEMPS = (85, 80, 75, 70, 65)
MAX_ELF = 32 * 1024 * 1024
MAX_ZIP = 32 * 1024 * 1024
EXT_SHA = re.compile(r'[0-9a-f]{64}')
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


def release_options(repo, pin, matcher, maximum, *, allow_pinned_prerelease=False):
    try:
        releases = release_json(repo)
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
        key = version_key(tag)
        if key is None or key < version_key(pin['tag_name']):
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
                    and digest.startswith('sha256:') and EXT_SHA.fullmatch(digest[7:])):
                matches.append((name, url, digest[7:], size))
        if len(matches) == 1:
            name, url, digest, size = matches[0]
            # El pin conocido no se sustituye si se modifica el asset del mismo tag.
            if key == version_key(pin['tag_name']):
                a = pin['assets'][0]
                if (url, digest, size) != (a['browser_download_url'], a['digest'][7:], a['size']):
                    print(f'AVISO {repo} {tag}: asset publicado distinto del pin aprobado.')
                    continue
            if (tag, digest) not in seen:
                options.append((key, tag, published, name, url, digest, size))
                seen.add((tag, digest))
    return sorted(options, reverse=True)


def elf_hash(data, maximum=MAX_ELF):
    if (not 64 <= len(data) <= maximum or data[:6] != b'\x7fELF\x02\x01'
            or int.from_bytes(data[18:20], 'little') != 62):
        raise ValueError('No es un ELF x86-64 little endian válido')
    return hashlib.sha256(data).hexdigest()


def fetch_asset(url, digest, size, maximum):
    data = read_public(url, maximum)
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


def update_prefbar(entries):
    ident = 'prefbar'
    if ident in RETIRED:
        return
    old = entries.get(ident)
    for key, tag, day, name, url, digest, size in release_options(
            PREF_REPO, PREF_PIN,
            lambda n, t: n.lower() == f'prefbar_v{t.lstrip("v")}.elf', MAX_ELF):
        if old:
            previous = version_key(old.get('version'))
            if previous is None or previous >= key:
                return
        try:
            if elf_hash(fetch_asset(url, digest, size, MAX_ELF)) != digest:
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


def update_fan(entries, staged):
    olds = [entries.get(fan_id(t)) for t in FAN_TEMPS]
    for key, tag, day, _, url, digest, size in release_options(
            FAN_REPO, FAN_PIN, lambda n, t: n == 'fan-target.zip', MAX_ZIP):
        previous = [version_key(x.get('version')) for x in olds if x]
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
            members, hashes = extract_fan(fetch_asset(url, digest, size, MAX_ZIP))
            additions, files = {}, {}
            for t in FAN_TEMPS:
                ident = fan_id(t)
                name = f'fan_target_{t}c.elf'
                relpath = fan_relpath(tag, name)
                direct = REPO_URL + relpath.as_posix()
                old = entries.get(ident)
                if (old and version_key(old.get('version')) == key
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


def update_new_elfs(entries):
    for ident, title, repo, pin, filename, category, allow_pre, desc in NEW_SPECS:
        if is_retired({'id': ident, 'category': category}):
            continue
        old = entries.get(ident)
        try:
            options = release_options(repo, pin, lambda n, t: n == filename,
                                      MAX_ELF, allow_pinned_prerelease=allow_pre)
            for key, tag, day, name, url, digest, size in options:
                if old:
                    previous = version_key(old.get('version'))
                    if previous is None or previous >= key:
                        break  # Sin downgrades ni sustitución de tags desconocidos.
                try:
                    data = fetch_asset(url, digest, size, MAX_ELF)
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

PROJECTS = [
 ('ps5-litejb','Edigax/PS5-LiteJB','PS5 LiteJB',r'PS5_LiteJB_v\d+\.\d+\.\d+\.elf','v1.0.3',False,'Instalador del acceso PS5 LiteJB en pantalla de inicio para funcionamiento offline. Compatibilidad FW 3.00-13.60 declarada por el autor; sin prueba propia en 7.20, 11.40 o 11.60. Ejecutar solo para instalar o actualizar; no sustituir otros componentes automáticamente.','ESENCIALES','PS5_LiteJB_{tag}.elf'),
 ('ps5cleanup','xXBneutzerNameXx/PS5-Cleanup','PS5 Cleanup',r'ps5cleanup_v\d+(?:\.\d+){1,3}\.elf','v1.7',False,'Utilidad de mantenimiento de almacenamiento y eliminación selectiva de archivos y aplicaciones propios. Comienza en modo de simulación. Hacer copia previa de las partidas y comprobar cada selección antes de confirmar; evitar la limpieza completa. Usar solo en red local de confianza. Compatibilidad con 7.20, 11.40 y 11.60 pendiente de comprobación.','UTILIDADES','ps5cleanup_{tag}.elf'),
 ('fps-global','GustaDevPS5/fps-global-releases','FPS Global (GTA VI)',r'FPS-Global-v\d+(?:\.\d+){1,3}-PS5-13\.60\.elf','v1.0.3',True,'Parches de rendimiento de GustaDevPS5 para GTA VI PPSA38500 01.002.001 y 01.002.002: calidad 1260p o rendimiento 1080p con reescalado nominal a 4K, objetivo de 60 FPS (no garantizados), primera persona experimental y Force Close. En v1.0.3 el autor declara FW 11.40+ y pruebas comunitarias en 11.40, 11.60 y 13.60; no compatible con 7.20. No combinar con Leonida, VI-Patch u otros parches de rendimiento equivalentes. Solo modo historia, no usar online. Codigo fuente privado; consultar requisitos de cada release.','TRUCOS / PARTIDAS','FPS-Global-{tag}-PS5-13.60.elf'),
 ('omnipad-ce','jpemendonca/OmniPad-CE','OmniPad CE',r'OmniPad-CE\.elf','v1.7.3',False,'Mandos adicionales por USB, receptor 2.4 GHz o adaptador Bluetooth USB separado; conserva la radio interna para DualSense. FW 7.00-13.60 declarado; pruebas principalmente en 13.60. No combinar con LibrePadPS5 ni compartir el adaptador USB Bluetooth con HearBridge.','MANDOS / AUDIO'),
 ('kstuff-ng','EchoStretch/kstuff-ng','KStuff-NG',r'kstuff(?:[-_]?ng)?(?:[-_]v?\d+(?:\.\d+){1,3})?\.elf','v1.00',True,'Rama independiente BETA. No combinar con otro KStuff o HEN que lo incluya.','ESENCIALES'),
 ('lpz-framegen','Lilpez/LPZ-Framegen','LPZ Framegen',r'lpz_framegen\.elf','v1.2.1',False,'Experimental: PS5 base, GTA VI PPSA38500 01.002.001; HDR desactivado. No combinar con otros generadores o desbloqueadores FPS.'),
 ('ps5-mvfg-base','Swordpdf/ps5-mvfg','PS5-MVFG / FGNG',r'(?:mvfg120|(?:ps5[-_])?fgng(?:[-_]v?\d+(?:\.\d+){1,3}(?:[-_]beta\d+)?)?)\.elf','v0.9',True,'Experimental, PS5 y PS5 Pro. Generacion de fotogramas interpolados (no FPS nativos). Consultar requisitos y compatibilidad en cada release oficial; v0.9 requiere Lossless.dll propia. No combinar con LPZ, otros generadores de fotogramas ni parches FPS equivalentes. Solo modo historia. Compatibilidad 7.20, 11.40 y 11.60 pendiente de prueba propia.'),
 ('ps5-fsr-framegen','Darkatek7/ps5-fsr-framegen','PS5 FSR Framegen',r'ps5-fsr-framegen-v\d+(?:\.\d+){1,3}\.elf','v0.2.0',True,'Experimental FSR 3: 30 a 60 FPS interpolados, HDR/SDR. GTA VI PPSA38500 01.002.001. Solo probado en Slim 13.00; otros FW sin confirmar. Requiere config.txt oficial en /data/lpz/config.txt (ver release); comparte configuracion con LPZ, conservar copia. No combinar generadores ni desbloqueadores FPS.','DESARROLLO / AVANZADO','ps5-fsr-framegen-{tag}.elf'),
 ('ps5-web-file-manager','owendswang/ps5-web-file-manager','PS5 Web File Manager',r'web-file-mgr-v\d+(?:\.\d+){1,3}\.elf','v1.14',False,'Gestor web de archivos de PS5: copiar, mover, borrar, permisos, editor de texto y acceso SMB/FTP/WebDAV. Servicio HTTP desde puerto 8888 o siguiente libre; instala acceso en pantalla multimedia. Lanzar solo cuando se necesite; no exponer a redes no confiables.','UTILIDADES'),
 ('mediaplayerclassic-ps5','MisterTemaki/MediaPlayerClassicPS5','Media Player Classic PS5',r'MediaPlayerClassicPS5-v\d+(?:\.\d+){1,3}\.elf','v1.7.1',False,'Reproductor multimedia nativo. Para v1.7.1 el autor documenta pruebas en firmware 13.60; compatibilidad con 7.20, 11.40 y 11.60 pendiente. Revisar requisitos de cada version.','UTILIDADES','MediaPlayerClassicPS5-{tag}.elf'),
 ('ps5-medic','strongt1me/ps5-medic-ui-tool','PS5 Medic',r'ps5medic-launcher\.elf','v0.6.3',False,'Instalador de la aplicacion de diagnostico y comprobacion del sistema, con informes y reparaciones reversibles. Castellano. El autor documenta pruebas limitadas en 12.00; consultar dependencias y hacer copia antes de reparar.','UTILIDADES'),
 ('ps5save','heni0xyz/PS5Save','PS5Save',r'backup\.elf','v4',False,'Copias automaticas de partidas propias y archivos configurados en USB con historial diario. v4 evita copias completas innecesarias al iniciar o salir del reposo. Revisar backup.conf, destino y espacio antes de usar; no activar en paralelo con otros servicios de backup.','TRUCOS / PARTIDAS'),
 ('tom-ps5-usbnet','wujiezero/tom-ps5-usbnet','tom-PS5-USBNet',r'tom-ps5-usbnet\.elf','v0.5.0',False,'Utilidad de red local para adaptadores Ethernet USB, transferencias y acceso a archivos del NAS. Consultar adaptadores y requisitos en el origen. No exponer servicios a Internet; compatibilidad en nuestros firmwares pendiente.','ARCHIVOS / RED'),
]

def update_project(entries, project):
    ident,repo,title,pattern,minimum,beta,detail,*metadata=project
    category = metadata[0] if metadata else 'DESARROLLO / AVANZADO'
    if is_retired({'id': ident, 'category': category}):
        return
    exact_name = metadata[1] if len(metadata) > 1 else None
    # CleanUP 1.7 supera 32 MiB; ampliar el límite solo para este proyecto.
    maximum = 64 * 1024 * 1024 if ident == 'ps5cleanup' else MAX_ELF
    old=entries.get(ident)
    try:
        options=[]
        for rel in release_json(repo):
            tag=str(rel.get('tag_name',''))
            # PS5Save usa versiones enteras (v4, v5, ...); no cambiar la regla del resto.
            valid_tag = STABLE_TAG.fullmatch(tag) or (ident == 'ps5save' and re.fullmatch(r'v\d+', tag))
            # Excepcion aprobada para FGNG: solo betas numeradas oficiales, nunca builds de prueba sueltas.
            if ident == 'ps5-mvfg-base':
                valid_tag = valid_tag or re.fullmatch(r'v?1\.\d+\.\d+-beta[1-9]\d*', tag)
                if rel.get('prerelease') and not re.fullmatch(r'v?1\.\d+\.\d+-beta[1-9]\d*', tag):
                    continue
            if rel.get('draft') or not valid_tag: continue
            if rel.get('prerelease') and not beta: continue
            key=version_key(tag)
            if key is None or key<version_key(minimum): continue
            day=str(rel.get('published_at') or '')[:10]
            try: date.fromisoformat(day)
            except ValueError: continue
            matches=[]
            for a in rel.get('assets',[]):
                name=str(a.get('name','')); url=str(a.get('browser_download_url','')); digest=str(a.get('digest','')); size=a.get('size')
                if exact_name is not None and name != exact_name.format(tag=tag): continue
                if ident == 'ps5cleanup' and tag == 'v1.7' and digest != 'sha256:95805443e3a1bd5e4187dcdd4b30d6edab26e865b7d05590b9d98e1759cb0a3e':
                    continue  # No sustituir el activo v1.7 publicado por el autor.
                if (re.fullmatch(pattern,name,re.I) and a.get('state')=='uploaded' and isinstance(size,int) and 64<=size<=maximum and url==f'https://github.com/{repo}/releases/download/{tag}/{name}' and digest.startswith('sha256:') and EXT_SHA.fullmatch(digest[7:])):
                    matches.append((name,url,digest[7:],size))
            if len(matches)==1: options.append((key,tag,day,*matches[0]))
        for key,tag,day,name,url,digest,size in sorted(options,reverse=True):
            if old:
                oldkey=version_key(old.get('version'))
                if oldkey is None or oldkey>=key: return
            try:
                data=fetch_asset(url,digest,size,maximum)
                if elf_hash(data, maximum)!=digest: raise ValueError('ELF SHA-256 incorrecto')
                display_title = ('FGNG' if key[0] >= 1 else 'PS5-MVFG') if ident == 'ps5-mvfg-base' else title
                catalog_title = title if ident == 'ps5cleanup' else f'{display_title} {tag} EXPERIMENTAL'
                entries[ident]=entry(old,ident,catalog_title,name,tag,category,f'https://github.com/{repo}/releases',url,digest,day,detail+' NO AUTOCARGAR. Sin prueba física propia.')
                print(f'{title} {tag}: ELF verificado')
                return
            except (OSError,ValueError,TypeError,KeyError) as exc: print(f'AVISO {title}: {exc}')
        print(f'{title}: sin nuevo ELF verificable; se conserva catálogo')
    except (OSError,ValueError,TypeError,KeyError) as exc: print(f'AVISO {title}: {exc}')

# Auxiliary Manager updater. It is identified by its real function and is not
# represented as Payload Manager's reserved, official self-update entry.
def update_manager_updater(entries):
    ident = 'hkl-manager-updater'
    repo = 'hiddenkernellab/PLDMGR-install-update'
    filename = 'HK-Manager-Updater.elf'
    try:
        options = []
        for rel in release_json(repo):
            tag = str(rel.get('tag_name', ''))
            match = re.fullmatch(r'v(\d+)\.(\d+)\.(\d+)(-beta)?', tag)
            if rel.get('draft') or not match:
                continue
            matches = [a for a in rel.get('assets', [])
                       if a.get('name') == filename and a.get('state') == 'uploaded']
            if len(matches) != 1:
                continue
            asset = matches[0]
            url = f'https://github.com/{repo}/releases/download/{tag}/{filename}'
            digest = str(asset.get('digest', ''))
            size = asset.get('size')
            if (asset.get('browser_download_url') != url or
                    not digest.startswith('sha256:') or
                    not EXT_SHA.fullmatch(digest[7:]) or
                    not isinstance(size, int) or
                    not 64 <= size <= MAX_ELF):
                continue
            published = str(rel.get('published_at') or '')[:10]
            try:
                date.fromisoformat(published)
            except ValueError:
                continue
            key = tuple(map(int, match.group(1, 2, 3))) + (match.group(4) is None,)
            options.append((key, tag, published, url, digest[7:], size))
        if not options:
            print('HK plmngr update: sin release compatible verificable')
            return
        _, tag, published, url, digest, size = max(options)
        data = fetch_asset(url, digest, size, MAX_ELF)
        if elf_hash(data) != digest:
            raise ValueError('ELF SHA-256 no coincide')
        old = entries.get(ident) or entries.get('pldmgr-install-update')
        item = dict(old or {})
        item.update({
            'id': ident, 'icon_key': ident,
            'name': 'HK plmngr update',
            'filename': filename, 'version': tag,
            'category': 'ESENCIALES',
            'source': f'https://github.com/{repo}/releases',
            'url': url, 'source_direct': url,
            'checksum': digest,
            'last_update': published,
            'description': 'EXPERIMENTAL. Utilidad auxiliar que descarga la ultima release estable oficial de Payload Manager, verifica el SHA-256 publicado por GitHub y conserva la configuracion de autoload existente. DNS independiente; no inicia nanoDNS. NO AUTOCARGAR; sin prueba fisica PS5. La actualizacion integrada desde el repositorio oficial sigue siendo la via recomendada. Gestiona /data/ps5_autoloader/autoload.txt: conserva las entradas existentes y añade pldmgr.elf si falta, o crea el TXT si no existe. No autocargar el actualizador.'
        })
        entries[ident] = item
        entries.pop('pldmgr-install-update', None)
        print(f'HK plmngr update {tag}: ELF verificado y catalogado')
    except (OSError, ValueError, TypeError, KeyError) as exc:
        print(f'AVISO HK plmngr update: {exc}')

def exclude_retired(catalog, icons):
    removed_keys = set(RETIRED)
    kept = []
    for item in catalog['payloads']:
        if is_retired(item):
            removed_keys.add(item['icon_key'])
        else:
            kept.append(item)
    catalog['payloads'] = kept
    used_keys = {item['icon_key'] for item in kept}
    for key in removed_keys - used_keys:
        icons['icons'].pop(key, None)

# Flujo explícito; no se sustituyen funciones ni se ejecutan fuentes históricas.
PROJECT_IDS = frozenset(p[0] for p in PROJECTS)
SPECIAL_REFRESH_IDS = PROJECT_IDS | NEW_IDS | {fan_id(t) for t in FAN_TEMPS} | {'prefbar'}

def refresh_catalog_item(item, cache):
    return item if item['id'] in SPECIAL_REFRESH_IDS else refresh(item, cache)

def apply_review_warning(entries):
    item = entries.get('ps5-web-file-manager')
    warning = ('AVISO v1.15: evitar cambios recursivos de permisos en datos importantes; '
               'incidencia #47 de archivos inaccesibles, recuperados posteriormente. '
               'Hacer copia previa y comprobar permisos; sin pérdida irreversible confirmada.')
    if item and item.get('version') == 'v1.15' and warning not in str(item.get('description', '')):
        item['description'] = str(item.get('description', '')).strip() + ' ' + warning

def transform(catalog, icons, offline=False):
    newcat, newicons = transform_base(catalog, icons, offline,
                                     refresh_item=refresh_catalog_item)
    entries = {x['id']: x for x in newcat['payloads']}
    staged = {}
    if not offline:
        update_prefbar(entries)
        update_fan(entries, staged)
        update_new_elfs(entries)
        for project in PROJECTS:
            update_project(entries, project)
        update_manager_updater(entries)
        if 'hkl-manager-updater' in entries:
            old_icon = newicons['icons'].get('pldmgr-install-update')
            if old_icon and not newicons['icons'].get('hkl-manager-updater'):
                newicons['icons']['hkl-manager-updater'] = old_icon
            newicons['icons'].pop('pldmgr-install-update', None)
    apply_review_warning(entries)
    if 'kstuff-ng' in entries:
        entries['kstuff-ng']['category'] = 'ESENCIALES'
    for ident in ('ps5-medic', 'ps5-payload-websrv'):
        item = entries.get(ident)
        warning = 'EN VIGILANCIA: revisar compatibilidad y estabilidad antes de recomendar; no autocargar sin prueba.'
        if item and warning not in str(item.get('description', '')):
            item['description'] = str(item.get('description', '')).strip() + ' ' + warning
    order = {c: i for i, c in enumerate(CATEGORIES)}
    newcat['payloads'] = sorted(entries.values(), key=lambda x: (
        order.get(x.get('category'), 999), str(x.get('name', '')).casefold()))
    for item in newcat['payloads']:
        k = item['icon_key']
        if not newicons['icons'].get(k):
            newicons['icons'][k] = icon_fallback()
    exclude_retired(newcat, newicons)
    validate(newcat, newicons)
    return newcat, newicons, staged

def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--offline', action='store_true', help='Sin API; conserva los payloads nuevos ya catalogados')
    ap.add_argument('--dry-run', action='store_true', help='Verifica y muestra los cambios sin escribir archivos')
    args = ap.parse_args()
    try:
        cat_path, icon_path = ROOT / 'payloads.json', ROOT / 'icons.json'
        oldcat, oldicons = cat_path.read_bytes(), icon_path.read_bytes()
        cat, icons = json.loads(oldcat), json.loads(oldicons)
        newcat, newicons, staged = transform(cat, icons, args.offline)
        audit_catalog(newcat)
        changes = [(p, p.read_bytes() if p.exists() else None, data) for p, data in staged.items()]
        for p, old, new in ((cat_path, oldcat, newcat), (icon_path, oldicons, newicons)):
            if json.loads(old) != new:
                changes.append((p, old, rendered(new)))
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
                atomic_bytes(p, new)
                done.append((p, old, new))
        except BaseException:
            for p, old, new in reversed(done):
                if p.exists() and p.read_bytes() == new:
                    if old is None:
                        p.unlink()
                    else:
                        atomic_bytes(p, old)
            raise
        return 0
    except (OSError, ValueError, KeyError, TypeError, RuntimeError) as exc:
        print(f'ERROR: {exc}', file=sys.stderr)
        return 1

if __name__ == '__main__':
    raise SystemExit(main())
