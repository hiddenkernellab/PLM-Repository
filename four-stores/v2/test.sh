set -eu
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
if [ ! -f visuals.h ]; then
  curl -fsSL https://raw.githubusercontent.com/LaRazaDelSol/wings-app/90fd5a89d349ae1c833b8b72438a36cf1e7984e3/app/sce_sys/icon0.png -o "$d/icon.png"
  sudo apt-get update -qq && sudo apt-get install -y libcurl4-openssl-dev python3-pil fonts-dejavu-core
  /usr/bin/python3 visuals.py "$d/icon.png"
fi
cc -std=c11 -O2 -Wall -Wextra -Werror tests.c -o "$d/test"
(cd "$d" && ./test)
python3 gen_asset.py /etc/ssl/certs/ca-certificates.crt assets_cacert_pem.h hk_cacert_pem
cc -std=c11 -O2 -Wall -Wextra -DPREVIEW main.c -lcurl -o "$d/preview"
(cd "$d" && ./preview && test -s grid.raw && test -s list.raw)
