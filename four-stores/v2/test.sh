set -eu
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
if [ ! -f visuals.h ] || [ ! -f browser_page.h ] || [ ! -f launcher-icon.png ]; then
  while read -r idx digest url; do
    curl -fsSL --retry 2 --max-time 25 --max-filesize 2097152 "$url" -o "$d/$idx.png" || echo "Sin icono $idx"
  done < icons.txt
  "${PYTHON:-python3}" visuals.py "$d"
fi
python3 gen_asset.py launcher-icon.png launcher_icon.h hkl_launcher_icon
cc -std=c11 -O2 -Wall -Wextra -Werror web_begin_test.c -o "$d/web-begin"
(cd "$d" && ./web-begin)
cc -std=c11 -O2 -Wall -Wextra -Werror shortcut_test.c -o "$d/shortcut"
mkdir "$d/shortcut-root"
(cd "$d/shortcut-root" && ../shortcut)
cc -std=c11 -O2 -Wall -Werror startup_test.c -o "$d/startup"
"$d/startup"
cc -std=c11 -O2 -Wall -Wextra -Werror tests.c -lz -o "$d/test"
(cd "$d" && ./test)
python3 gen_asset.py /etc/ssl/certs/ca-certificates.crt assets_cacert_pem.h hk_cacert_pem
cc -std=c11 -O1 -Wall -Wextra -Werror -Wno-unused-function launch_test.c -pthread -lcurl -lz -o "$d/launch"
mkdir "$d/launch-root"
(cd "$d/launch-root" && mkdir mnt && ../launch && ../launch)
cc -std=c11 -O2 -Wall -Wextra -DPREVIEW main.c -lz -lcurl -o "$d/preview"
(cd "$d" && ./preview && test -s grid.raw && test -s list.raw)
if [ -n "${PREVIEW_DIR:-}" ]; then
  mkdir -p "$PREVIEW_DIR"
  "${PYTHON:-python3}" - "$d" "$PREVIEW_DIR" <<'PY'
from PIL import Image
from pathlib import Path
import sys
for name in ('grid','list','page2'):
    raw=(Path(sys.argv[1])/(name+'.raw')).read_bytes()
    Image.frombytes('RGB',(1920,1080),raw,'raw','BGRX').save(Path(sys.argv[2])/(name+'.png'))
PY
fi

if [ "${BROWSER_TEST:-0}" = 1 ]; then
  cc -std=c11 -O1 -Wall -Wextra -Werror -DHKL_LOCAL_ROOT -DHKL_BROWSER_TEST -Wno-unused-function main.c -lcurl -lz -o "$d/web"
  python3 browser_test.py "$d/web"
  cp /tmp/stores-page*.png "${PREVIEW_DIR:?}/"
fi
