#!/bin/bash
# Script to update the reference screenshots used in tests
cp -v "target/screenshots/f99_000.png" "tests/screens/0_default.png"
cp -v "target/screenshots/f99_001.png" "tests/screens/1_roll.png"
cp -v "target/screenshots/f99_002.png" "tests/screens/2_side_view.png"
cp -v "target/screenshots/f99_003.png" "tests/screens/3_city_shot.png"
cp -v "target/screenshots/f99_004.png" "tests/screens/4_all_ground_city_view.png"
cp -v "target/screenshots/f99_005.png" "tests/screens/5_roll_regression_missing_top.png"
cp -v "target/screenshots/f99_006.png" "tests/screens/6_mountain_clipping.png"

