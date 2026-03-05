#!/usr/bin/env bash
set -euo pipefail

RED='\033[0;31m'
GREEN='\033[0;32m'
NC='\033[0m' # No Color
METRIC_THRESHOLD=0.05
CHECK_FAILED=0
CHECK_FAILURES=""

# Load common config
source "$(dirname "$0")/common.sh"

DOSBOX_HOST_LOG="target/DOSBOX_E2E_HOST.LOG"

function check_dosbox_host_errors() {
    if [ -f "$DOSBOX_HOST_LOG" ] && grep -qiE "ERROR CPU:|ROM BASIC NOT IMPLEMENTED" "$DOSBOX_HOST_LOG"; then
        echo -e "${RED}DOSBox reported CPU/ROM errors.${NC}"
        echo -e "\n--- DOSBox host log ($DOSBOX_HOST_LOG) ---"
        cat "$DOSBOX_HOST_LOG" || true
        echo -e "\n--- DOS stdout log (target/TESTS.LOG) ---"
        cat target/TESTS.LOG || true
        cleanup
        exit 1
    fi
}

check_screenshot() {
    local screenshot=$1
    local reference=$2

    if [ -f "$screenshot" ]; then
        # Use ImageMagick compare with PSNR metric.
        # compare writes the metric to stderr.
        # Output format is typically "inf" (perfect) or a float dB value.
        # We use awk to extract the first token to be safe against "val (norm)" formats.
        METRIC=$(compare -metric PSNR "$screenshot" "$reference" /dev/null 2>&1 | awk -F'[()]' '{print $2}' || true)
        
        if [ $(echo "$METRIC < $METRIC_THRESHOLD" | bc -l) -eq 1 ]; then
            check_alive
            echo -e "Screenshots ${reference} matched ${NC} (metric: $METRIC)"
        else
            CHECK_FAILED=1
            echo -e "Screenshots ${reference} did not match ${screenshot} ${RED}FAILED${NC} (metric: $METRIC)"
        fi
    else
        CHECK_FAILED=1
        CHECK_FAILURES+="Regression test FAILED: No screenshot generated ($screenshot)\n"
    fi
}

function check_alive() {
    if ! kill -0 $PID 2>/dev/null; then
        echo -e "Programm crashed. ${RED}Test FAILED${NC}"
        cleanup
        exit 1
    fi

    # Even if the process is alive, DOSBox can report serious CPU/ROM issues.
    check_dosbox_host_errors
}

function send_key() {
    local key=$1
    xdotool search --name "F99-test" key --window "%@" ${key} || check_alive
    sleep 0.1
}

function send_keydown() {
    local key=$1
    xdotool search --name "F99-test" key --window "%@" ${key}
    sleep 0.1
}

function send_keyup() {
    local key=$1
    xdotool search --name "F99-test" key --window "%@" ${key}
    sleep 0.1
}

function take_screenshot() {
# wait for rendering to stabilize
    sleep 1
    check_alive
    send_key "F12+p"
# make sure to not move until screenshot is taken
    sleep 0.5
    check_alive
}

function send_location() { 
    location=$1
    xdotool search --name "F99-test" type --window "%@" "_l${location}_" || true
    sleep 0.1
}

function send_view(){
    orientation=$1
    xdotool search --name "F99-test" type --window "%@" "_v${orientation}_" || true
    sleep 0.1
}

function reset_view() {
    xdotool search --name "F99-test" type --window "%@" "_r" || true
}

function quit_game() {
    xdotool search --name "F99-test" key --window "%@" q || true
    sleep 0.5
    cleanup
    sleep 1
}

function cleanup() {
   kill $PID > /dev/null 2>&1 || true
} 

# Regression test
trap cleanup EXIT

function run_game() {
    mkdir -p target
    rm -f "$DOSBOX_HOST_LOG" target/TESTS.LOG
    flatpak run com.dosbox_x.DOSBox-X -conf .vscode/dosbox-test.conf \
        -c "f99.exe /vblank /static > TESTS.LOG" \
        -c "exit" \
        >"$DOSBOX_HOST_LOG" 2>&1 &
    export PID=$!
    sleep 2
    check_alive
}

echo "Running regression test..."
mkdir -p target/screenshots || true
rm -rf target/screenshots/* || true
run_game

echo "Testing default view..."
reset_view
take_screenshot

echo "Testing roll..."
send_location "0,20,0"
send_view "1,0,8"
take_screenshot

echo "Testing side view..."
send_location "-20,2,16"
send_view "0,33,33"
take_screenshot

echo "City shot"
send_location "148,8,69"
send_view "78,354,326"
take_screenshot

echo "All ground city view"
send_location "-1,64,39"
send_view "317,317,0"
take_screenshot


echo "Regression missing tops"
send_location "32,44,49"
send_view "27,339,70"
take_screenshot

echo "Mountain clipping"
send_location "-1689,68,1351"
send_view "358,0,0"
take_screenshot

check_screenshot "target/screenshots/f99_000.png" "tests/screens/0_default.png"
check_screenshot "target/screenshots/f99_001.png" "tests/screens/1_roll.png"
check_screenshot "target/screenshots/f99_002.png" "tests/screens/2_side_view.png"
check_screenshot "target/screenshots/f99_003.png" "tests/screens/3_city_shot.png"
check_screenshot "target/screenshots/f99_004.png" "tests/screens/4_all_ground_city_view.png"
check_screenshot "target/screenshots/f99_005.png" "tests/screens/5_roll_regression_missing_top.png"
check_screenshot "target/screenshots/f99_006.png" "tests/screens/6_mountain_clipping.png"

quit_game

check_dosbox_host_errors

if [ "$CHECK_FAILED" -eq 1 ]; then
    echo -e "${RED}Regression test FAILED${NC}:"
    exit 1
fi

echo -e "${GREEN}All regression tests passed!${NC}"

