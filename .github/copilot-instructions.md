# Copilot Instructions for F99 Project

## Project Overview
- **Product**: "F99", a 3D flight simulator. DOS on the 8086.
- **I/O**: Keyboard input, EGA graphics output. No sound.

## Architecture
- `Object3D` models objects in 3D space (vertices, color, fill style). Subclasses extend it.
- `Engine3D` handles 3D-to-2D projection, clipping, culling. Painter's algorithm for draw order.
- Immediate-mode rendering: each frame, `Object3D` renders itself onto the screen.

## Code Standards
- **Language**: C++98 (Watcom compiler). Headers in `./watcom_h/`.
- **Design**:
  - Modular classes with headers. Avoid statics and globals. Prefer classes over structs. Prefer accessors/mutators over public fields.
  - Separation of concerns: Game Logic vs Rendering vs Input.
- **Performance (8086 constraints)**:
  - Optimize for 16-bit memory and processing. No FPU.
  - No dynamic allocation (`new`/`malloc`) on the hot path.
  - Use `inline` keyword for small functions; don't manually inline code.
  - Pass large data structures by reference/pointer, not by value.
  - 16-bit fixed-point arithmetic, no `float`/`double`, avoid `long`. See `f99types.h`.
  - Use the narrowest type possible (`char` when it fits, `unsigned` when non-negative). Prefer types from `f99types.h`.
- **Quality**:
  - Use `assert()` over run-time checks.
  - Document method/function declarations.

## Key Modules
- **Game loop**: `source/f99.cpp`
- **3D / Math**: `source/3d/` — `engine3d.h`, `object3d.h`, `math3d.h`, `fixedarithmetics.h`, `observer.h`
- **Graphics**: `source/graphics/` — `graphics.h` (API), `ega.h` (hardware)
- **Scene**: `source/scene/scene.h`
- **Types**: `source/misc/f99types.h`

## Workflow
- **Build**: VS Code task `Build F99`. Artifacts go to `target/`.
- **Unit tests**: VS Code task `Unit tests`. Fast; output in console and `target/TESTS.LOG`.
- **E2E tests**: VS Code task `E2E tests`. Slower; may break after rendering changes. **Always ask before running** (interferes with the desktop).
- **Run**: VS Code task `Run F99` (DOSBox). Logs via serial port to `./serial.log`.

## Testing Rules
- Avoid temporary or throwaway unit tests/scripts. Only add tests that are meant to stay in the codebase.
- When adding tests, place them in the existing test files under `tests/`.