"""Pack the upstream Wings icon and text glyphs for CPU VideoOut."""
from PIL import Image, ImageFont, ImageDraw
from pathlib import Path
import hashlib, sys
p=Path(sys.argv[1])
assert hashlib.sha256(p.read_bytes()).hexdigest()=="59efa0cd2245693cf726fe58c8a1becb1fdf23c023ca7d8de907ce95be48504a"
im=Image.open(p).convert("RGB")
assert im.size==(512,512)
font=ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",26,layout_engine=ImageFont.Layout.BASIC)
with open("visuals.h","w") as f:
    print("static const unsigned char glyph[256][1025]={",file=f)
    for i in range(256):
        cell=Image.new("L",(32,32))
        c=chr(i) if 32<=i<127 or i>=160 else " "
        ImageDraw.Draw(cell).text((0,0),c,font=font,fill=255)
        print("{",round(font.getlength(c)),",",",".join(map(str,cell.tobytes())),"},",file=f)
    print("};\nstatic const unsigned char icon[512*512*3]={",file=f)
    raw=im.tobytes()
    for i in range(0,len(raw),128):
        print(",".join(map(str,raw[i:i+128])),",",file=f)
    print("};",file=f)
