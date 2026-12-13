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
# Bundle only the already verified upstream PNGs. No third-party requests from the UI.
import base64, json
icons={i:'data:image/png;base64,'+base64.b64encode((Path(sys.argv[1])/(str(i)+'.png')).read_bytes()).decode() for i in images}
# Original square launcher art (no third-party trademark).
app=Image.new("RGB",(512,512),"#091323")
d=ImageDraw.Draw(app)
d.rounded_rectangle((24,24,488,488),radius=84,fill="#183553",outline="#65dfbd",width=10)
for x,y,c in [(105,100,"#65dfbd"),(276,100,"#e1eaff"),(105,270,"#e1eaff"),(276,270,"#65dfbd")]:
    d.rounded_rectangle((x,y,x+130,y+130),radius=24,fill=c)
app.save("launcher-icon.png")
favicon="data:image/png;base64,"+base64.b64encode(Path("launcher-icon.png").read_bytes()).decode()
page=Path('menu.html').read_text().replace('/*ICON_DATA*/{}',json.dumps(icons)).replace('/*APP_ICON*/',favicon).encode()
with open('browser_page.h','w') as f:
    print('static const char menu_page[] =',file=f)
    for i in range(0,len(page),2048):
        print('"' + ''.join(chr(b) if 32<=b<127 and b not in (34,92,63) else ('\\%03o'%b) for b in page[i:i+2048])+'"',file=f)
    print(';',file=f)
