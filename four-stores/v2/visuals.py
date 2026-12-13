"""Pack upstream icons and text glyphs for CPU VideoOut."""
from PIL import Image, ImageFont, ImageDraw
from pathlib import Path
import hashlib, sys
images={}
for line in Path('icons.txt').read_text().splitlines():
    idx,digest,url=line.split()
    p=Path(sys.argv[1])/(idx+'.png')
    if not p.exists() or hashlib.sha256(p.read_bytes()).hexdigest()!=digest:
        print("Temporary monogram for",idx)
        continue
    im=Image.open(p)
    if im.size==(512,512):
        images[int(idx)]=im.convert("RGBA")
font=ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",26,layout_engine=ImageFont.Layout.BASIC)
with open("visuals.h","w") as f:
    print("static const unsigned char glyph[256][1025]={",file=f)
    for i in range(256):
        cell=Image.new("L",(32,32))
        c=chr(i) if 32<=i<127 or i>=160 else " "
        ImageDraw.Draw(cell).text((0,0),c,font=font,fill=255)
        print("{",round(font.getlength(c)),",",",".join(map(str,cell.tobytes())),"},",file=f)
    print("};",file=f)
    for idx,im in images.items():
        print(f"static const unsigned char image{idx}[]={{",file=f)
        raw=im.tobytes()
        for i in range(0,len(raw),128):
            print(",".join(map(str,raw[i:i+128])),",",file=f)
        print("};",file=f)
    print("static const unsigned char *const icons[14]={",file=f)
    for idx in images:
        print(f"[{idx}]=image{idx},",file=f)
    print("};",file=f)
