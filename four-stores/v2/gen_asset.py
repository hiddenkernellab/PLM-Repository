from pathlib import Path
import sys

if len(sys.argv)!=4:
    raise SystemExit('usage: gen_asset.py INPUT OUTPUT SYMBOL')
raw=Path(sys.argv[1]).read_bytes()
sym=sys.argv[3]
out=[f'/* Generated public CA bundle for verified HTTPS. */',
     f'static const unsigned char {sym}[] = {{']
for offset in range(0,len(raw),16):
    out.append('    '+''.join(f'0x{x:02x},' for x in raw[offset:offset+16]))
out.append('};')
out.append(f'static const unsigned int {sym}_len = sizeof({sym});')
Path(sys.argv[2]).write_text('\n'.join(out)+'\n')
