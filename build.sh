#!/usr/bin/env bash
# Builds the PengVIn version from source/: compiled/rtc/, a folder for PengVIn's mods folder, and release/RTC-PengVIn-<version>.zip with it.
# Needs g++ (C++20) and Python 3.
set -euo pipefail
cd -- "$(dirname -- "$0")"
mod=compiled/rtc
rm -rf "$mod"; mkdir -p "$mod" release
g++ -std=c++20 -O2 -fPIC -shared -s -fvisibility=hidden -fvisibility-inlines-hidden -fno-gnu-unique -Wall -Wextra \
    -Isource/pengvin -Isource/plugin -Wl,-z,defs,-z,now,-z,relro,--version-script=source/pengvin/exports.map \
    source/plugin/rtc.cpp -o "$mod/librtc.so"
cp source/pengvin/package/* "$mod/"
{ # they have to go with it
    printf 'RTC\n\n'; cat LICENSE
    printf '\nVISE, whose plugin interface RTC uses\n\n'; cat licenses/VISE.txt
    printf '\nPengVIn, whose mod interface RTC uses\n\n'; cat licenses/PENGVIN.txt
} > "$mod/LICENSE"
version=$(sed -n 's/^version = "\(.*\)"/\1/p' "$mod/mod.toml")
grep -q "RTC_VERSION \"$version\"" source/plugin/rtc.cpp || { echo "mod.toml and rtc.cpp have different versions."; exit 1; }
zip="release/RTC-PengVIn-$version.zip"
rm -f "$zip"
(cd compiled && python3 -m zipfile -c "../$zip" rtc/)
echo "Built $mod and $zip."
