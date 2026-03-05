---
name: hashcodes
description: Update reference hashcodes for unit tests
---
Some unit tests fail because the rendering implementation has changed and the hashcodes which they compute on the virtual graphics buffer are out of date. Update the reference hashcodes by running the unit tests and recording new hashcodes. Follow these steps:

1. Run unit tests.
2. If tests succeed, terminate.
3. If tests fail, find the test name and hash code of the failed test from logs.
4. Replace the reference hashcode with the actual hashcode.
5. Continue with step 1.