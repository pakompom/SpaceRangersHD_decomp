#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/../../.." && pwd)"
: "${SRHD_GOG_ROOT:?set SRHD_GOG_ROOT to the GOG install directory}"
: "${VITASDK:?set VITASDK to the VitaSDK root}"
: "${PSP2CGC:?set PSP2CGC to the psp2cgc wrapper}"

build_dir="${BUILD_DIR:-/tmp/srhd-vita-build}"
out_dir="$root/.local/vita-test"
pkg="$SRHD_GOG_ROOT/DATA/mainmenu.pkg"
lang="$SRHD_GOG_ROOT/CFG/Eng/Lang.dat"
main="$SRHD_GOG_ROOT/CFG/Main.dat"
cache="$SRHD_GOG_ROOT/CFG/CacheData.dat"
english="$SRHD_GOG_ROOT/DATA/english.pkg"
arcade="$SRHD_GOG_ROOT/DATA/arcade.pkg"

cmake -S "$root/port/cpp" -B "$build_dir" \
  -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake" \
  -DCMAKE_BUILD_TYPE=Release \
  -DPSP2CGC="$PSP2CGC"
cmake --build "$build_dir" -j4

mkdir -p "$out_dir"
cp "$build_dir/srhd_vita_slice.vpk" "$out_dir/srhd_vita_slice.vpk"

extract_dir="$out_dir/ui-extract"
rm -rf "$extract_dir"
if [ -n "${PKG_EXTRACT:-}" ] && [ -x "$PKG_EXTRACT" ]; then
  for prefix in DATA/FormLoadRobot DATA/FormLoadAB DATA/FormMods DATA/FormLoadQuest; do
    "$PKG_EXTRACT" "$SRHD_GOG_ROOT/DATA/forms.pkg" "$extract_dir" "$prefix"
  done
  for sheet in DATA/Ship/x0.hai DATA/Ship/x1.hai DATA/Ship/x2.hai; do
    "$PKG_EXTRACT" "$SRHD_GOG_ROOT/DATA/ships.pkg" "$extract_dir" "$sheet"
  done
fi


python3 - "$pkg" "$lang" "$main" "$cache" "$english" "$extract_dir" \
         "$arcade" "$out_dir/srhd-vita-test-data.zip" <<'PY'
import os
import sys
import zipfile

source, lang, main, cache, english, extract, arcade, target = (
    sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4], sys.argv[5],
    sys.argv[6], sys.argv[7], sys.argv[8])
scripts = source.replace("mainmenu.pkg", "scripts.pkg")
with zipfile.ZipFile(target, "w", zipfile.ZIP_STORED) as archive:
    # Fixed timestamps keep the archive reproducible across GOG file mtimes.
    for path, name in ((source, "DATA/mainmenu.pkg"),
                       (scripts, "DATA/scripts.pkg"),
                       (lang, "CFG/Eng/Lang.dat"),
                       (main, "CFG/Main.dat"),
                       (cache, "CFG/CacheData.dat"),
                       (english, "DATA/english.pkg"),
                       (arcade, "DATA/arcade.pkg")):
        info = zipfile.ZipInfo(name, date_time=(2025, 1, 1, 0, 0, 0))
        info.compress_type = zipfile.ZIP_STORED
        with open(path, "rb") as handle:
            archive.writestr(info, handle.read())
    if os.path.isdir(extract):
        for root, _, files in os.walk(extract):
            for name in files:
                full = os.path.join(root, name)
                rel = os.path.relpath(full, extract).replace(os.sep, "/")
                info = zipfile.ZipInfo(rel, date_time=(2025, 1, 1, 0, 0, 0))
                info.compress_type = zipfile.ZIP_STORED
                with open(full, "rb") as handle:
                    archive.writestr(info, handle.read())
    readme = zipfile.ZipInfo("README.txt", date_time=(2025, 1, 1, 0, 0, 0))
    readme.compress_type = zipfile.ZIP_STORED
    archive.writestr(
        readme,
        "Copy DATA/mainmenu.pkg, DATA/scripts.pkg, CFG/Eng/Lang.dat,\n"
        "CFG/Main.dat, CFG/CacheData.dat and DATA/english.pkg to\n"
        "ux0:/data/srhd/ on the Vita.\n"
        "No executable or other game files are\n"
        "included.\n",
    )
PY

cd "$out_dir"
sha256sum srhd_vita_slice.vpk srhd-vita-test-data.zip > SHA256SUMS
