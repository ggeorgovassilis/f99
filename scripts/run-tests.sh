#!/usr/bin/env bash
set -euo pipefail

RED='\033[0;31m'
GREEN='\033[0;32m'
NC='\033[0m' # No Color

# Load common config
source "$(dirname "$0")/common.sh"

echo "Building Tests..."

mkdir -p target

# Clean test artifacts and object files.
rm -f target/tests.exe target/TESTS.LOG target/DEBUG.LOG target/TEST.BMP target/*.o

# Build flags for unit tests. We compile the whole source tree with F99_TESTS so
# RenderGfx is a concrete GraphicsT<VirtualBufferDevice> everywhere.
# -zq keeps OpenWatcom tools from printing banners/version info.
COMPILER_FLAGS="-bt=dos -0 -zq -s -ml -dF99_TESTS"

echo "Compiling source (F99_TESTS)..."

for f in $(find source -name '*.cpp'); do
    # Skip the program entrypoint (tests.exe provides its own main).
    if [ "$f" == "source/f99.cpp" ]; then
        continue
    fi
    relpath="${f#source/}"
    flatname="${relpath//\//_}"
    objname="${flatname%.cpp}.o"
    echo "Compiling $relpath -> $objname"
    wpp $COMPILER_FLAGS -fo="target/$objname" "$f"
done
# 1. Compile test_main.cpp
echo "Compiling test_main.cpp..."
wpp $COMPILER_FLAGS -i=source -fo="target/test_main.o" "tests/test_main.cpp"

# 1b. Compile test group runners (split to stay within 64K segment limits)
echo "Compiling test_group_a.cpp..."
wpp $COMPILER_FLAGS -i=source -fo="target/test_group_a.o" "tests/test_group_a.cpp"
echo "Compiling test_group_b.cpp..."
wpp $COMPILER_FLAGS -i=source -fo="target/test_group_b.o" "tests/test_group_b.cpp"
echo "Compiling test_group_c.cpp..."
wpp $COMPILER_FLAGS -i=source -fo="target/test_group_c.o" "tests/test_group_c.cpp"

# 2. Compile debug.cpp with TEST_MODE (overrides the normal debug module)
echo "Compiling debug.cpp (TEST_MODE)..."
wpp $COMPILER_FLAGS -dTEST_MODE -fo="target/debug_test.o" "source/debug/debug.cpp"

# 2.5 Compile ega_ram_device.cpp
echo "Compiling ega_ram_device.cpp..."
wpp $COMPILER_FLAGS -i=source -fo="target/ega_ram_device.o" "tests/ega_ram_device.cpp"

# 2.6 Compile render_device_test_helpers.cpp
echo "Compiling render_device_test_helpers.cpp..."
wpp $COMPILER_FLAGS -i=source -fo="target/render_device_test_helpers.o" "tests/render_device_test_helpers.cpp"

# 3. Link
echo "Linking tests.exe..."

# Construct list of files to link
# Start with test specific ones
FILES="file target/test_main.o file target/debug_test.o file target/test_group_a.o file target/test_group_b.o file target/test_group_c.o"

# Add all other objects from target/ except f99.o and debug_debug.o
# Note: build-f99.sh produces flattened names like 3d_math3d.o
for f in target/*.o; do
    base=$(basename "$f")
    # Skip main entry point, debug module, and test-specific objects (already listed above)
    if [ "$base" == "f99.o" ] || [ "$base" == "debug_debug.o" ] || [ "$base" == "test_main.o" ] || [ "$base" == "debug_test.o" ] || [[ "$base" == test_group_*.o ]]; then
        continue
    fi
    FILES="$FILES file $f"
done

wlink name target/tests.exe system dos library clibl library plibl option quiet option map=target/tests.map option stack=20000 $FILES

echo "Compilation successful."

# Run tests in DOSBox
echo "Running tests in DOSBox..."
DOSBOX_HOST_LOG="target/DOSBOX_TESTS_HOST.LOG"
rm -f "$DOSBOX_HOST_LOG"

set +e
timeout --preserve-status 10s \
    flatpak run com.dosbox_x.DOSBox-X -silent -conf .vscode/dosbox-test.conf \
        -c "tests.exe > TESTS.LOG" \
        -c "exit" \
    >"$DOSBOX_HOST_LOG" 2>&1
EXIT_CODE=$?
set -e

# timeout returns 124 by default, but with --preserve-status it can return the
# child's signal exit code (128+signal) when it terminates DOSBox.
if [ $EXIT_CODE -eq 124 ] || [ $EXIT_CODE -eq 137 ] || [ $EXIT_CODE -eq 143 ]; then
    echo -e "${RED}Tests failed with a timeout (exit=$EXIT_CODE)!${NC}"
    echo -e "\n--- DOSBox host log ($DOSBOX_HOST_LOG) ---"
    cat "$DOSBOX_HOST_LOG" || true
    echo -e "\n--- DOS stdout log (target/TESTS.LOG) ---"
    cat target/TESTS.LOG || true
    exit 1
fi

if [ $EXIT_CODE -ne 0 ]; then
    echo -e "${RED}DOSBox exited with error (exit=$EXIT_CODE).${NC}"
    echo -e "\n--- DOSBox host log ($DOSBOX_HOST_LOG) ---"
    cat "$DOSBOX_HOST_LOG" || true
    echo -e "\n--- DOS stdout log (target/TESTS.LOG) ---"
    cat target/TESTS.LOG || true
    exit 1
fi

# If DOSBox managed to exit cleanly, still fail the run if it reported CPU/ROM
# issues (these currently do not appear in TESTS.LOG).
if [ -f "$DOSBOX_HOST_LOG" ] && grep -qiE "ERROR CPU:|ROM BASIC NOT IMPLEMENTED" "$DOSBOX_HOST_LOG"; then
    echo -e "${RED}DOSBox reported CPU/ROM errors.${NC}"
    echo -e "\n--- DOSBox host log ($DOSBOX_HOST_LOG) ---"
    cat "$DOSBOX_HOST_LOG" || true
    echo -e "\n--- DOS stdout log (target/TESTS.LOG) ---"
    cat target/TESTS.LOG || true
    exit 1
fi

sleep 1 # Give DOSBox a moment to flush output
# Check output
if [ -f target/TESTS.LOG ]; then
    echo -e "Test Log:"
    cat target/TESTS.LOG
    if grep -q "ALL TESTS PASSED" target/TESTS.LOG; then
        echo -e "${GREEN}Unit Tests Passed!${NC}"
    else
        echo -e "${RED}Unit Tests Failed!${NC}"
        exit 1
    fi
else
    echo -e "${RED}Test log not found!${NC}"
    exit 1
fi
