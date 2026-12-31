#!/usr/bin/env bash
# Build the ChromaLarp Windows installer (NSIS, run under Wine on Linux).
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
DEPS="${CHROMALARP_WIN_DEPS:-$HOME/Projects/chromalarp-win-deps}"
DIST="${CHROMALARP_WINDOWS_DIST:-$HOME/Projects/ChromaLarp-Windows}"
STAGE="${CHROMALARP_INSTALLER_STAGE:-/tmp/chromalarp-installer-stage}"
MAKENSIS="$DEPS/nsis/nsis-3.10/makensis.exe"
export WINEPREFIX="${WINEPREFIX:-$HOME/.wine}"
export WINEDEBUG="${WINEDEBUG:--all}"
export CHROMALARP_FONT_DIR="${CHROMALARP_FONT_DIR:-$DEPS/fonts}"
export CHROMALARP_LOGO="$REPO_ROOT/program_info/org.chromalarp.ChromaLarp.png"

rm -rf "$STAGE"
mkdir -p "$STAGE/assets" "$STAGE/art-png"
cp -a "$DIST"/. "$STAGE"/
rm -f "$STAGE/portable.txt"
cp "$REPO_ROOT/program_info/chromalarp.ico" "$STAGE/assets/chromalarp.ico"

# Always ship the complete Qt imageformats plugin set (Modrinth serves WebP
# icons, so a missing qwebp.dll makes mod icons blank on Windows).
if [[ -d "$DEPS/Qt/plugins/imageformats" ]]; then
    mkdir -p "$STAGE/imageformats"
    cp -a "$DEPS/Qt/plugins/imageformats/." "$STAGE/imageformats/"
fi

python3 "$SCRIPT_DIR/gen_art.py" "$STAGE/art-png"
python3 - "$STAGE/art-png" "$STAGE/assets" <<'PY'
import glob, os, sys
from PIL import Image
src, dst = sys.argv[1], sys.argv[2]
for f in glob.glob(os.path.join(src, '*.png')):
    Image.open(f).convert('RGB').save(os.path.join(dst, os.path.splitext(os.path.basename(f))[0] + '.bmp'), 'BMP')
PY

cp "$SCRIPT_DIR/installer.nsi" "$STAGE/installer.nsi"
(cd "$STAGE" && wine "$MAKENSIS" -NOCD installer.nsi)
cp "$STAGE/ChromaLarp-Setup.exe" "$(dirname "$DIST")/ChromaLarp-Setup.exe"
echo "Installer built: $(dirname "$DIST")/ChromaLarp-Setup.exe"
