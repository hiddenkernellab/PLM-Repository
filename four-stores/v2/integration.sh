set -eu
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
cc -std=c11 -O2 -Wall -Wextra -Werror integration.c -lz -lcurl -o "$d/verify"
cd "$d"
curl -fsSL --proto '=https' --max-filesize 67108864 "https://github.com/romanocry/EmuStore-PS5/releases/download/v0.3.1/EmuStore-PS5-v0.3.1.zip" -o old.zip
echo '58d9547fe25a546770b25de36a41c1048243eab7f59faa3c91a89e4c27937ed3  old.zip' | sha256sum -c -
unzip -q old.zip 'PPSA97631/*'
echo preserved > PPSA97631/user.cfg
./verify
test "$(cat mnt/usb0/homebrew/.hkl-*/previous/user.cfg)" = preserved
test -f homebrew/.hkl-*/previous/eboot.bin
echo 'PASS recovery and retention of user data in previous folder'
