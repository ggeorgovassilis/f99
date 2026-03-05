#!/usr/bin/env bash
set -euo pipefail

# Load common config
source "$(dirname "$0")/common.sh"
RED='\033[0;31m'
GREEN='\033[0;32m'
NC='\033[0m' # No Color
WATCOM_DIR="./watcom/binl"

package_release_media() {
    local exe_path="target/f99.exe"
    local fpsavg_bas="tools/dosutils/FPSAVG.BAS"
    local fpsavg_bat="tools/dosutils/FPSAVG.BAT"
    local dest_img="${DEST_FAT12_IMG:-${DEST_FAT16_IMG:-target/f99-fat12.img}}"
    local floppy_kb="${FAT12_FLOPPY_KB:-1440}"

    if [[ ! -f "$exe_path" ]]; then
        echo "Warning: $exe_path not found; skipping packaging steps."
        return 0
    fi

    if ! [[ "$floppy_kb" =~ ^[0-9]+$ ]] ||
       [[ "$floppy_kb" != "360" && "$floppy_kb" != "720" &&
          "$floppy_kb" != "1200" && "$floppy_kb" != "1440" &&
          "$floppy_kb" != "2880" ]]; then
        echo "Warning: FAT12_FLOPPY_KB=$floppy_kb is invalid; using 1440KB"
        floppy_kb=1440
    fi

    if ! command -v mkfs.fat >/dev/null 2>&1; then
        echo "Warning: mkfs.fat not found; skipping FAT12 image creation."
        return 0
    fi
    if ! command -v mcopy >/dev/null 2>&1; then
        echo "Warning: mcopy (mtools) not found; skipping FAT12 image creation."
        return 0
    fi
    if ! command -v mdir >/dev/null 2>&1; then
        echo "Warning: mdir (mtools) not found; skipping FAT12 image verification."
    fi

    mkdir -p "$(dirname "$dest_img")"
    echo "Creating FAT12 floppy image (${floppy_kb}KB): $dest_img"
    rm -f "$dest_img"

    # -C creates an image file with DOS-floppy-compatible geometry/BPB.
    if ! mkfs.fat -C -F 12 -n F99 "$dest_img" "$floppy_kb" >/dev/null; then
        echo "Warning: failed to format FAT12 image: $dest_img"
        return 0
    fi

    if [[ ! -f "$fpsavg_bas" ]]; then
        echo "Warning: missing helper script: $fpsavg_bas"
    fi
    if [[ ! -f "$fpsavg_bat" ]]; then
        echo "Warning: missing helper script: $fpsavg_bat"
    fi

    if mcopy -o -i "$dest_img" "$exe_path" ::F99.EXE >/dev/null &&
       mcopy -o -i "$dest_img" "$fpsavg_bas" ::FPSAVG.BAS >/dev/null &&
       mcopy -o -i "$dest_img" "$fpsavg_bat" ::FPSAVG.BAT >/dev/null; then
        echo "Created FAT12 image with F99.EXE, FPSAVG.BAS and FPSAVG.BAT: $dest_img"
    else
        echo "Warning: failed to copy one or more files into $dest_img"
    fi
}

echo "Building F99..."

mkdir -p target

# Clean previous build artifacts
rm -f target/f99.exe target/*.o

# Compile all source files
# We flatten the structure: source/3d/math3d.cpp -> target/3d_math3d.o
# This avoids name collisions.
for f in $(find source -name '*.cpp'); do
    # Create a flat name: source/3d/math3d.cpp -> 3d_math3d.o
    # 1. Remove 'source/' prefix
    relpath="${f#source/}"
    # 2. Replace / with _
    flatname="${relpath//\//_}"
    # 3. Change extension to .o
    objname="${flatname%.cpp}.o"
    
    echo "Compiling $relpath -> $objname"
    "$WATCOM_DIR/wpp" "$COMPILER_FLAGS" -fo="target/$objname" "$f"
done

# Link
echo "Linking f99.exe..."

if [[ "${LINK_ELIMINATE:-0}" == "1" ]]; then
    "$WATCOM_DIR/wcl" $LINKER_FLAGS -"option eliminate" -fe="target/f99.exe" -fm="target/f99.map" target/*.o
else
    "$WATCOM_DIR/wcl" $LINKER_FLAGS -fe="target/f99.exe" -fm="target/f99.map" target/*.o
fi

if [[ "${REPORT_UNUSED:-0}" == "1" ]]; then
    echo "\nUnused code report (from target/f99.map):"
    scripts/find-unused-code.sh --summary target/f99.map
fi

package_release_media

echo -e "${GREEN}Build successful!${NC}"
