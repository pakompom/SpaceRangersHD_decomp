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

cmake -S "$root/port/cpp" -B "$build_dir" \
  -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake" \
  -DCMAKE_BUILD_TYPE=Release \
  -DPSP2CGC="$PSP2CGC"
cmake --build "$build_dir" -j4

mkdir -p "$out_dir"
cp "$build_dir/srhd_vita_slice.vpk" "$out_dir/srhd_vita_slice.vpk"

python3 - "$pkg" "$lang" "$main" "$cache" "$out_dir/srhd-vita-test-data.zip" <<'PY'
import sys
import zipfile

source, lang, main, cache, target = (sys.argv[1], sys.argv[2], sys.argv[3],
                                     sys.argv[4], sys.argv[5])
scripts = source.replace("mainmenu.pkg", "scripts.pkg")
with zipfile.ZipFile(target, "w", zipfile.ZIP_STORED) as archive:
    # Fixed timestamps keep the archive reproducible across GOG file mtimes.
    for path, name in ((source, "DATA/mainmenu.pkg"),
                       (scripts, "DATA/scripts.pkg"),
                       (lang, "CFG/Eng/Lang.dat"),
                       (main, "CFG/Main.dat"),
                       (cache, "CFG/CacheData.dat")):
        info = zipfile.ZipInfo(name, date_time=(2025, 1, 1, 0, 0, 0))
        info.compress_type = zipfile.ZIP_STORED
        with open(path, "rb") as handle:
            archive.writestr(info, handle.read())
    readme = zipfile.ZipInfo("README.txt", date_time=(2025, 1, 1, 0, 0, 0))
    readme.compress_type = zipfile.ZIP_STORED
    archive.writestr(
        readme,
        "Copy DATA/mainmenu.pkg, DATA/scripts.pkg, CFG/Eng/Lang.dat,\n"
        "CFG/Main.dat and CFG/CacheData.dat to ux0:/data/srhd/ on the Vita.\n"
        "No executable or other game files are\n"
        "included.\n",
    )
PY

cd "$out_dir"
sha256sum srhd_vita_slice.vpk srhd-vita-test-data.zip > SHA256SUMS
