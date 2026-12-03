#!/usr/bin/env python3
"""HiddenKernel PLM — 2026-12-02. Conserva la base publicada el 30-11.
Opciones: --offline, --dry-run. Nuevas entradas experimentales, sin autocarga.
"""
import hashlib
import re
import subprocess
import sys
import urllib.request
from pathlib import Path
from datetime import date
ROOT = Path(__file__).resolve().parent
BLOB = '3fec2a67db5412a394a02bcd16ff106c37271398'

def load_base():
    try:
        data = subprocess.check_output(['git','cat-file','blob',BLOB], cwd=ROOT, timeout=15, stderr=subprocess.DEVNULL)
    except (OSError, subprocess.SubprocessError):
        if '--offline' in sys.argv:
            raise RuntimeError('Falta el blob anterior en el historial local')
        url = 'https://api.github.com/repos/hiddenkernellab/PLM-Repository/git/blobs/' + BLOB
        import json, base64
        with urllib.request.urlopen(urllib.request.Request(url, headers={'User-Agent':'HiddenKernel-PLM'}), timeout=30) as f:
            data = base64.b64decode(json.load(f)['content'])
    if hashlib.sha1(b'blob '+str(len(data)).encode()+b'\0'+data).hexdigest()!=BLOB:
        raise ValueError('Base anterior no coincide')
    ns={'__name__':'_hkl_previous','__file__':str(ROOT/'actualizador.py')}
    exec(compile(data,'base-20261130','exec'),ns)
    return ns

PROJECTS = [
 ('kstuff-ng','EchoStretch/kstuff-ng','KStuff-NG',r'kstuff(?:[-_]?ng)?(?:[-_]v?\d+(?:\.\d+){1,3})?\.elf','v1.00',True,'Rama independiente BETA. No combinar con otro KStuff o HEN que lo incluya.'),
 ('lpz-framegen','Lilpez/LPZ-Framegen','LPZ Framegen',r'lpz_framegen\.elf','v1.2.1',False,'Experimental: PS5 base, GTA VI PPSA38500 01.002.001; HDR desactivado. No combinar con otros generadores o desbloqueadores FPS.'),
 ('ps5-mvfg-base','Swordpdf/ps5-mvfg','PS5-MVFG Base',r'baseps5\.elf','v0.5',False,'Experimental. Consultar requisitos de memoria GPU y Lossless.dll propia en la documentación oficial. No combinar con LPZ.'),
 ('ps5-fsr-framegen','Darkatek7/ps5-fsr-framegen','PS5 FSR Framegen',r'ps5-fsr-framegen-v\d+(?:\.\d+){1,3}\.elf','v0.2.0',True,'Experimental FSR 3: 30 a 60 FPS interpolados, HDR/SDR. GTA VI PPSA38500 01.002.001. Solo probado en Slim 13.00; otros FW sin confirmar. Requiere config.txt oficial en /data/lpz/config.txt (ver release); comparte configuracion con LPZ, conservar copia. No combinar generadores ni desbloqueadores FPS.','DESARROLLO / AVANZADO','ps5-fsr-framegen-{tag}.elf'),
 ('ps5-web-file-manager','owendswang/ps5-web-file-manager','PS5 Web File Manager',r'web-file-mgr-v\d+(?:\.\d+){1,3}\.elf','v1.14',False,'Gestor web de archivos de PS5: copiar, mover, borrar, permisos, editor de texto y acceso SMB/FTP/WebDAV. Servicio HTTP desde puerto 8888 o siguiente libre; instala acceso en pantalla multimedia. Lanzar solo cuando se necesite; no exponer a redes no confiables.','UTILIDADES'),
 ('mediaplayerclassic-ps5','MisterTemaki/MediaPlayerClassicPS5','Media Player Classic PS5',r'MediaPlayerClassicPS5-v\d+(?:\.\d+){1,3}\.elf','v1.7.1',False,'Reproductor multimedia nativo. Para v1.7.1 el autor documenta pruebas en firmware 13.60; compatibilidad con 7.20, 11.40 y 11.60 pendiente. Revisar requisitos de cada version.','UTILIDADES','MediaPlayerClassicPS5-{tag}.elf'),
]

def update_project(prev,base,entries,project):
    ident,repo,title,pattern,minimum,beta,detail,*metadata=project
    category = metadata[0] if metadata else 'DESARROLLO / AVANZADO'
    exact_name = metadata[1] if len(metadata) > 1 else None
    old=entries.get(ident)
    try:
        options=[]
        for rel in base['release_json'](repo):
            tag=str(rel.get('tag_name',''))
            if rel.get('draft') or not prev['STABLE_TAG'].fullmatch(tag): continue
            if rel.get('prerelease') and not beta: continue
            key=base['version_key'](tag)
            if key is None or key<base['version_key'](minimum): continue
            day=str(rel.get('published_at') or '')[:10]
            try: date.fromisoformat(day)
            except ValueError: continue
            matches=[]
            for a in rel.get('assets',[]):
                name=str(a.get('name','')); url=str(a.get('browser_download_url','')); digest=str(a.get('digest','')); size=a.get('size')
                if exact_name is not None and name != exact_name.format(tag=tag): continue
                if (re.fullmatch(pattern,name,re.I) and a.get('state')=='uploaded' and isinstance(size,int) and 64<=size<=prev['MAX_ELF'] and url==f'https://github.com/{repo}/releases/download/{tag}/{name}' and digest.startswith('sha256:') and prev['SHA'].fullmatch(digest[7:])):
                    matches.append((name,url,digest[7:],size))
            if len(matches)==1: options.append((key,tag,day,*matches[0]))
        for key,tag,day,name,url,digest,size in sorted(options,reverse=True):
            if old:
                oldkey=base['version_key'](old.get('version'))
                if oldkey is None or oldkey>=key: return
            try:
                data=prev['fetch_asset'](base,url,digest,size,prev['MAX_ELF'])
                if prev['elf_hash'](data)!=digest: raise ValueError('ELF SHA-256 incorrecto')
                entries[ident]=prev['entry'](old,ident,f'{title} {tag} EXPERIMENTAL',name,tag,category,f'https://github.com/{repo}/releases',url,digest,day,detail+' NO AUTOCARGAR. Sin prueba física propia.')
                print(f'{title} {tag}: ELF verificado')
                return
            except (OSError,ValueError,TypeError,KeyError) as exc: print(f'AVISO {title}: {exc}')
        print(f'{title}: sin nuevo ELF verificable; se conserva catálogo')
    except (OSError,ValueError,TypeError,KeyError) as exc: print(f'AVISO {title}: {exc}')

# Auxiliary Manager updater. It is identified by its real function and is not
# represented as Payload Manager's reserved, official self-update entry.
def update_manager_updater(prev, base, entries):
    ident = 'hkl-manager-updater'
    repo = 'hiddenkernellab/PLDMGR-install-update'
    filename = 'HK-Manager-Updater.elf'
    try:
        options = []
        for rel in base['release_json'](repo):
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
                    not prev['SHA'].fullmatch(digest[7:]) or
                    not isinstance(size, int) or
                    not 64 <= size <= prev['MAX_ELF']):
                continue
            published = str(rel.get('published_at') or '')[:10]
            try:
                date.fromisoformat(published)
            except ValueError:
                continue
            key = tuple(map(int, match.group(1, 2, 3))) + (match.group(4) is None,)
            options.append((key, tag, published, url, digest[7:], size))
        if not options:
            print('HiddenKernel Manager Updater: sin release compatible verificable')
            return
        _, tag, published, url, digest, size = max(options)
        data = prev['fetch_asset'](base, url, digest, size, prev['MAX_ELF'])
        if prev['elf_hash'](data) != digest:
            raise ValueError('ELF SHA-256 no coincide')
        old = entries.get(ident) or entries.get('pldmgr-install-update')
        item = dict(old or {})
        item.update({
            'id': ident, 'icon_key': ident,
            'name': 'HiddenKernel Manager Updater',
            'filename': filename, 'version': tag,
            'category': 'ESENCIALES',
            'source': f'https://github.com/{repo}/releases',
            'url': url, 'source_direct': url,
            'checksum': digest,
            'last_update': published,
            'description': 'EXPERIMENTAL. Utilidad auxiliar que descarga la ultima release estable oficial de Payload Manager, verifica el SHA-256 publicado por GitHub y conserva la configuracion de autoload existente. DNS independiente; no inicia nanoDNS. NO AUTOCARGAR; sin prueba fisica PS5. La actualizacion integrada desde el repositorio oficial sigue siendo la via recomendada.'
        })
        entries[ident] = item
        entries.pop('pldmgr-install-update', None)
        print(f'HiddenKernel Manager Updater {tag}: ELF verificado y catalogado')
    except (OSError, ValueError, TypeError, KeyError) as exc:
        print(f'AVISO HiddenKernel Manager Updater: {exc}')

# Retiradas de catálogo aprobadas por el usuario el 2026-12-02.
# Se conserva el historial y los binarios existentes; no volver a publicar estos IDs.
RETIRED_CATALOG = frozenset({'fgg-playpods', 'fan-target-65c', 'fan-target-70c', 'fan-target-75c', 'payload-manager'})

def exclude_retired(catalog, icons):
    removed_keys = set(RETIRED_CATALOG)
    kept = []
    for item in catalog['payloads']:
        if item['id'] in RETIRED_CATALOG:
            removed_keys.add(item['icon_key'])
        else:
            kept.append(item)
    catalog['payloads'] = kept
    used_keys = {item['icon_key'] for item in kept}
    for key in removed_keys - used_keys:
        icons['icons'].pop(key, None)

def validate_catalog(base, catalog, icons):
    # Preserve the inherited validation policy, except the approved retirement.
    CATEGORIES, SHA, urlsplit, json, PINS, EXPERIMENTAL, RETIRED = (
        base[k] for k in ('CATEGORIES', 'SHA', 'urlsplit', 'json', 'PINS', 'EXPERIMENTAL', 'RETIRED'))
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
    required = {'nanodns', 'apr-emu-updater', 'ftpsrv', 'hiddenkernel-4stores', 'np-fake-signin', *PINS, EXPERIMENTAL['id']}
    if not required.issubset(ids) or RETIRED & ids:
        raise ValueError(f'Entradas esenciales ausentes o retiradas presentes: {required-ids}')
    if len(json.dumps(icons, ensure_ascii=False).encode()) > 4*1024*1024:
        raise ValueError('icons.json supera 4 MiB')

def main():
    if '--help' in sys.argv or '-h' in sys.argv:
        print(__doc__); return 0
    ns=load_base()
    prev=ns['load_previous']('--offline' in sys.argv)
    original=prev['transform']
    ids={p[0] for p in PROJECTS}
    def transform(base,catalog,icons,offline):
        # Web File Manager was explicitly restored; reconcile the historical exclusion.
        base['RETIRED'].discard('ps5-web-file-manager')
        base['RETIRED'].add('payload-manager')
        base['validate'] = lambda catalog, icons: validate_catalog(base, catalog, icons)
        refresh=base['refresh']
        base['refresh']=lambda item,cache: item if item['id'] in ids else refresh(item,cache)
        try: newcat,newicons,staged=original(base,catalog,icons,offline)
        finally: base['refresh']=refresh
        if offline:
            exclude_retired(newcat, newicons)
            base['validate'](newcat,newicons)
            return newcat,newicons,staged
        entries={x['id']:x for x in newcat['payloads']}
        for project in PROJECTS: update_project(prev,base,entries,project)
        update_manager_updater(prev,base,entries)
        if 'hkl-manager-updater' in entries:
            old_icon = newicons['icons'].get('pldmgr-install-update')
            if old_icon and not newicons['icons'].get('hkl-manager-updater'):
                newicons['icons']['hkl-manager-updater'] = old_icon
            newicons['icons'].pop('pldmgr-install-update', None)
        order={c:i for i,c in enumerate(base['CATEGORIES'])}
        newcat['payloads']=sorted(entries.values(),key=lambda x:(order.get(x.get('category'),999),str(x.get('name','')).casefold()))
        for ident in (ids | {'hkl-manager-updater'}) & entries.keys():
            k=entries[ident]['icon_key']
            if not newicons['icons'].get(k): newicons['icons'][k]=base['icon_fallback']()
        exclude_retired(newcat, newicons)
        base['validate'](newcat,newicons)
        return newcat,newicons,staged
    prev['transform']=transform
    return prev['main']()

if __name__=='__main__':
    try: raise SystemExit(main())
    except (OSError,ValueError,KeyError,TypeError,RuntimeError) as exc:
        print(f'ERROR: {exc}',file=sys.stderr); raise SystemExit(1)
