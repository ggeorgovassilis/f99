# F99 Stealth Fighter

F99 is a 3D flight simulator targeting DOS on the 8086 CPU, inspired by classics like "F-19 Stealth Fighter". 

![F99 Screenshot](docs/screenshot.png)

## Tech Stack
*   **Platform**: DOS (8086 real mode)
*   **Language**: C++98
*   **Graphics**: EGA 320x200px 16 colours
*   **Compiler**: Open Watcom v2

## Directory Structure
*   `source/` - Game source code
*   `scripts/` - Build, test, and utility scripts
*   `docs/` - Architecture and design documentation
*   `tests/` - Unit and End-to-End tests
*   `target/` - Build artifacts (compiled binaries, logs)
*   `watcom/` - symlink to the openwatcom directory

## Building & Running with Docker
```sh
docker build -t f99 .
docker run --rm --volume ./target:/app/target f99
```

Then run with `target\F99.EXE` in a DOS environment.

## Building on Linux (local)
Build the game with:

```sh
./scripts/build-f99.sh
```

The builder now packages release media automatically:

* `target/f99.exe` (main executable)
* FAT12 floppy image (default): `target/f99-fat12.img`

The floppy image is created as a DOS-compatible FAT12 floppy geometry (default `1440KB`) and includes:

* `F99.EXE`
* `FPSAVG.BAS`
* `FPSAVG.BAT`

### Builder packaging environment variables

You can override packaging output paths and floppy size:

* `DEST_ZIP` - destination zip path
* `DEST_FAT12_IMG` - destination FAT12 image path
* `FAT12_FLOPPY_KB` - floppy size in KB (`360`, `720`, `1200`, `1440`, `2880`)

Backward-compatible fallback variables are also supported:

* `DEST_FAT16_IMG`
* `FAT16_IMG_SIZE_MB`

## DOS FPS Averaging Script

For DOS environments with QBASIC, helper scripts are in `tools/dosutils/`:

* `FPSAVG.BAS` - parses `F99.LOG` and computes average FPS and average min-FPS
* `FPSAVG.BAT` - runs the BASIC script via `QBASIC /RUN`

Usage in DOS:

```bat
FPSAVG.BAT
```

This prints in the same style as the Linux helper script:

* `Average FPS (avg, min): <avg_fps> <avg_min_fps>`

### Testing
*   **Unit Tests**: `./scripts/run-tests.sh`
*   **E2E Tests**: `./scripts/run-e2e-tests.sh`

### Verification (recommended for refactors)
Run a stable baseline after each change:

```sh
./scripts/verify.sh
```

Optional slow pass:

```sh
./scripts/verify.sh --e2e
```

#### How E2E Tests Work
The End-to-End (E2E) tests ensure the game renders correctly by simulating a user session:
1.  **Launch**: The game is started in DOSBox-X via `scripts/run-e2e-tests.sh`.
2.  **Automation**: The script uses `xdotool` to send keyboard commands, moving the camera to predefined positions and angles.
3.  **Capture**: Screenshots are captured at specific points.
4.  **Verification**: New screenshots are compared against reference images in `tests/screens/` using ImageMagick's `compare` tool. Significant deviations cause the test to fail.

## Contributing

We welcome contributions! Please see our [CONTRIBUTING.md](CONTRIBUTING.md) guide for details. Note that all contributors must sign their commits (using `git commit -s`) to comply with our Developer Certificate of Origin (DCO) requirement.

## License & Acknowledgements

This program is free software: you can redistribute it and/or modify it under the terms of the **GNU General Public License Version 3** (see the `LICENSE` file).

**Open Watcom Verification / Attribution:**
This software is compiled using the [Open Watcom C/C++ compiler](http://openwatcom.org/). Portions of the resulting binary may contain compiled code from the Open Watcom runtime libraries, which are governed by the Sybase Open Watcom Public License version 1.0.

