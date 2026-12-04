#!/usr/bin/env python3
"""Host regression tests; no PS5, network or real user files."""
from pathlib import Path
import tempfile, hashlib, subprocess, json, os, sys, zipfile

src=Path(sys.argv[1]).resolve()
stores=[
 ("saawant12/orbit-store-ps5","PPSA99177.ffpkg","PPSA99177"),
 ("MyLuxy/overdrive","Overdrive.exfat","PPSA99058"),
 ("D3ATHLY/blackbox","PPSA11453.exfat","PPSA11453"),
 ("darkxex/ProsperoStore","PPSA99000.zip","PPSA99000"),
 ("B4ckd0orl/Padrino-Store","PadrinoStore.exfat","PPSA99059"),
]
with tempfile.TemporaryDirectory() as td:
 root=Path(td)/"homebrew"; other=Path(td)/"etaHEN"/"games"; mock=Path(td)/"mock"
 mount=Path(td)/"mnt"; usb=mount/"usb7"; ext=mount/"ext1"
 for d in (root,other,mock,usb/"homebrew",ext/"etaHEN"/"games"): d.mkdir(parents=True)
 (usb/"PPSA99177.ffpkg").write_bytes(b"USB Orbit")
 (usb/"homebrew"/"Overdrive.exfat").write_bytes(b"USB Overdrive")
 (ext/"etaHEN"/"games"/"PPSA11453").mkdir()
 (ext/"etaHEN"/"games"/"PPSA11453"/"user-data").write_bytes(b"external data")
 (ext/"etaHEN"/"games"/"unrelated.ffpkg").write_bytes(b"unrelated external")
 exe=Path(td)/"installer"
 subprocess.run(["cc","-std=c11","-DHKL_HOST_TEST",f'-DROOT="{root}"',f'-DROOT_ETAHEN="{other}"',f'-DHKL_MOUNT_ROOT="{mount}"',str(src),"-lz","-o",str(exe)],check=True)
 env=dict(os.environ,HKL_MOCK_DIR=str(mock))
 for repo,name,tid in stores:
  asset=mock/name
  if name.endswith(".zip"):
   with zipfile.ZipFile(asset,"w",compression=zipfile.ZIP_DEFLATED) as z:
    z.writestr(tid+"/eboot.bin",b"new prospero")
  else: asset.write_bytes(("new "+tid).encode())
  digest=hashlib.sha256(asset.read_bytes()).hexdigest()
  (mock/(repo.replace("/","_")+"_api.json")).write_text(json.dumps([{"assets":[{"name":name,"browser_download_url":f"https://github.com/{repo}/releases/download/v1/{name}","digest":"sha256:"+digest}]}]))
  for d in (root,other):
   (d/(tid+".ffpkg")).write_bytes(b"old")
  (other/tid).mkdir()
  (other/tid/"user-data").write_bytes(b"preserve")
 (other/"Overdrive-PPSA99058.exfat").write_bytes(b"old overdrive")
 (root/"PPSA01453.ffpkg").write_bytes(b"old BlackBox")
 (other/"PPSA01453").mkdir()
 (root/"unrelated.ffpkg").write_bytes(b"unrelated")
 subprocess.run([str(exe)],env=env,check=True)
 for _,name,tid in stores:
  dest=root/(tid if name.endswith(".zip") else name)
  assert dest.exists(),dest
  assert not (other/(tid+".ffpkg")).exists()
  assert not (other/tid).exists()
 assert not (other/"Overdrive-PPSA99058.exfat").exists()
 assert not (usb/"PPSA99177.ffpkg").exists()
 assert not (usb/"homebrew"/"Overdrive.exfat").exists()
 assert not (ext/"etaHEN"/"games"/"PPSA11453").exists()
 assert (ext/"etaHEN"/"games"/"unrelated.ffpkg").read_bytes()==b"unrelated external"
 assert any(p.read_bytes()==b"USB Orbit" for p in (usb/".hkl-stores-recovery").glob("*/hold/old-*") if p.is_file())
 assert any(p.read_bytes()==b"external data" for p in (ext/".hkl-stores-recovery").glob("*/hold/old-*/user-data"))
 assert not (root/"PPSA01453.ffpkg").exists()
 assert not (other/"PPSA01453").exists()
 assert (root/"unrelated.ffpkg").read_bytes()==b"unrelated"
 assert len(list((root/".hkl-install").glob("*/old-*/user-data")))==5
 assert (root/"PPSA99000"/"eboot.bin").read_bytes()==b"new prospero"
 # A corrupt asset must not remove the two old copies.
 (other/"PPSA99058.exfat").write_bytes(b"second")
 (usb/"Overdrive.exfat").write_bytes(b"external second")
 original=(root/"Overdrive.exfat").read_bytes()
 (mock/"Overdrive.exfat").write_bytes(b"corrupt")
 result=subprocess.run([str(exe)],env=env)
 assert result.returncode==1
 assert (other/"PPSA99058.exfat").read_bytes()==b"second"
 assert (usb/"Overdrive.exfat").read_bytes()==b"external second"
 assert (root/"Overdrive.exfat").read_bytes()==original
 # Shared legacy ID and symlinks are preserved, not silently deleted.
 (root/"ORBT00001").mkdir()
 (root/"ORBT00001"/"user-data").write_bytes(b"legacy")
 (other/"PPSA99059.exfat").symlink_to(root/"unrelated.ffpkg")
 result=subprocess.run([str(exe)],env=env)
 assert result.returncode==1
 assert (root/"ORBT00001"/"user-data").read_bytes()==b"legacy"
 assert (other/"PPSA99059.exfat").is_symlink()
 assert (root/"unrelated.ffpkg").read_bytes()==b"unrelated"
 print("Clean reinstall host regressions passed")
