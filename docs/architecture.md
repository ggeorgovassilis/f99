## F99 Rendering Pipeline — Architecture Summary

### 1. High-Level Flow (per frame)

The game loop in `source/f99.cpp` drives a classic **immediate-mode, page-flipped** pipeline: no retained draw command buffers and no z-buffer. Each frame:

```
Input → `FlightModel` update → `Observer` sync → Dirty selection → `Engine3D::renderScene()`
```

**Page flipping + dirty-region ping-pong:** EGA mode provides two physical pages. The main loop keeps **four** `DirtyRegions` instances as two pairs (one pair per page), so a page can erase *its own* previous frame via `(dirtyCurrent, dirtyPrevious)` without needing a full-screen clear every frame. A full-clear is forced whenever pitch/roll changes for a given page, because the horizon depends on those angles.

**Viewport split:** `Engine3D` renders the 3D world into the top portion of the screen (“world view”) and reserves a configurable bottom strip for the cockpit UI. Dirty regions only track pixels in the world view; cockpit widgets manage their own redraw.

---

### 2. Scene Data Model

`source/scene/scene.h` owns two separate object lists:

| List | Contents | Render pass |
|---|---|---|
| **Generic objects** | `Cuboid`, `Mountain3D`, landmarks, etc. | Painter-sorted (Phase D) |
| **Background objects** | `GroundSurface` patches | Separate pre-pass (Phase C½) |

`SceneBuilder` populates these procedurally at startup. Max capacity is `SCENE_MAX_OBJECTS` (200). Objects are allocated during scene build; the per-frame hot path is allocation-free.

---

### 3. Engine3D Pipeline Phases

Orchestrated in `source/3d/engine3d.cpp`:

#### Phase A — Frame setup
- `gfx.beginFrame()` primes EGA hardware state.
- `Observer::getViewMatrixHP()` yields the camera rotation as a `Matrix3x3HP` (Q2.14 fixed-point).
- `RenderContext` is assembled: bundles projection params (`zNear`, a single pixel `focal`, half-dimensions for the world view), the `DirtyRegions` reference, observer state, and cached ground-rotation matrix rows.

Notes:
- The game targets **EGA 320×200, 16 colors** (BIOS mode `0x0D`) with **two full pages** for page flipping.
- The vertical field-of-view is fixed at **70°**; `Engine3D` derives `focal` from the current world-view height.

#### Phase B — Visibility + depth sort
engine3d.cpp loops over generic scene objects and applies a **multi-stage culling cascade**:

1. **Relative position**: $\text{rel}_{28.4} = \text{obj.position} - \text{observerPos}$ (Q28.4).
2. **Coarse distance cull (32-bit)**: a Manhattan distance in raw Q28.4 is compared against an *effective* visibility distance (`visibilityDistance << 3`, with an additional ~10× extension for `OBJ_FAR_VISIBLE`). This lets far-visible landmarks cull correctly without first converting to Q12.4.
3. **Q12.4 conversion (with far-visible fallback)**: most objects convert deltas to Q12.4; `OBJ_FAR_VISIBLE` objects that overflow are scaled down to keep direction stable, and the scale factor is carried as `objectScaleShift`.
4. **View-space Z early-out**: compute Z only (3 multiplies) and apply the same visibility-distance check along view Z.
5. **Full view-space rotation**: 3×3 rotate to `viewSpaceOffset`.
6. **Frustum culling** (in `isObjectVisible`):
    $$|x| \le z \cdot \frac{halfW}{f} + r, \quad |y| \le z \cdot \frac{halfH}{f} + r$$
    using a conservative bounding radius $r$.
7. **Object normal culling**: world-space dot product of `relativePos · cullNormal > 0` → cull.

Survivors are **qsorted** by view-space depth `viewSpaceOffset.z` descending (far → near). Ties are broken by creation index for stability (ensures foundations draw before buildings).

#### Phase C — Background erase via dirty rectangles
engine3d.cpp redraws sky/ground **only** within the *previous* frame's dirty rectangles (or the whole world-view area if `forceFullClear`). The `Horizon` class (`source/horizon/horizon.*`) renders the sky/ground split using aligned rect fills where possible and trapezoids otherwise. For tilted horizons, a 16.16 fixed-point DDA stepper (`DDAStep16`) steps the horizon x-intercept per scanline; the step value is precomputed once per frame in `Horizon::prepare()` and reused across all dirty-region redraws. Dirty rect X extents are snapped to 8-pixel EGA byte boundaries by `DirtyRegions`.

#### Phase C½ — Ground surfaces (background layer)
engine3d.cpp renders `GroundSurface` objects in a **separate pass** *before* painter-sorted objects, so they never overdraw foreground geometry. There is a fast-path for `OBJ_GROUND` surfaces at world Y=0: it hoists the constant-Y matrix contribution and defers full X/Y rotation until after cheap Z-based culls.

#### Phase D — Object rendering (painter's algorithm)
engine3d.cpp iterates the sorted list far-to-near. A **global face mask** is computed once per frame by engine3d.cpp, checking the camera's forward-direction signs against the 6 axis-aligned face normals. Each object's `render()` receives this mask so it can skip impossible faces cheaply.

For far-visible landmarks, `Engine3D` also provides `RenderContext::objectScaleShift` per object, allowing renderers (notably `Mountain3D`) to scale down large view-space offsets without changing apparent size.

#### Phase E — Decorations / HUD
engine3d.cpp draws the `Cockpit` overlay: radar, altimeter, speedometer. The cockpit static frame is drawn **once per page** and cached. Each instrument performs its own per-page “did anything change at pixel granularity?” check and only clears/redraws when necessary. The radar clears its own background rectangle when it does redraw, and it is intentionally outside the world-view dirty-region system.

#### Phase F — Page flip
`gfx.endFrame()` → `gfx.submitPage()` programs the CRTC start address to display the just-rendered page, then switches the draw target for the next frame. Optional vblank sync prevents tearing.

---

### 4. How a Cuboid Becomes Pixels

cuboid.h / cuboid.cpp:

1. **Weak perspective basis**: compute a single scale from center depth ($s \approx f / z_{\text{center}}$), project the cuboid center, rotate the three object half-axes into view space, then project those half-axes into screen-space deltas. This produces a compact basis (center + 3 screen-space axis vectors) that drives all face fills.

2. **LOD selection** (distance-based, implemented as a cross-multiply to avoid division):
    - **Near-ish**: `renderAsTrihedral()` — fill up to 3 axis-aligned faces using the per-frame `globalFaceMask`.
    - **Far**: `renderAsSingleFace()` — draw a simple square “impostor” aligned with the horizon direction so it behaves nicely under roll.

3. **Face selection / culling**: cuboids are world-axis-aligned, so per-vertex backface tests are avoided. The engine computes a global face visibility mask once per frame, and cuboids simply choose faces accordingly.

4. **Rasterization**: faces are filled as convex parallelograms using `gfx.fillParallelogramFromEdges*()` (with optional precomputed edge slopes) → `RasterPrimitives` → `device.drawSpanSolid(xl, xr)`. Edge stepping uses a **DDA (Digital Differential Analyzer)** with 16.16 fixed-point accumulators (`DDAStep16` in `source/misc/dda_stepper.h`): each scanline step is a single 32-bit addition (ADD + ADC on 8086) with no branches or error-term bookkeeping. Screen clipping happens inside the scan conversion loops; no per-pixel work.

5. **Dirty tracking**: before drawing, the cuboid computes conservative screen-space bounds for the faces it will fill and adds them to `ctx.dirty`.

Related objects:
- `GroundSurface` uses the same weak-perspective + parallelogram fill approach.
- `Mountain3D` uses **full perspective** per vertex (divide by Z), performs **near-plane clipping** (to avoid exploding projection), and clips in screen space before triangle fills.

---

### 5. Graphics Layer Architecture

A **compile-time polymorphism** strategy avoids virtual dispatch in the hot loop:

```
GraphicsT<Device>          ← High-level API (trapezoids, triangles, parallelograms, rects)
    ↓ inlined calls
Device (EGA / EGARamDevice) ← Low-level span API (setLine, drawSpanSolid, etc.)
```

| Layer | Header | Role |
|---|---|---|
| **Device concept** | device_concept.h | Documents the compile-time "interface" (frame/paging + span primitives) |
| **EGA device** | ega.h | Real hardware: planar VRAM, bitmasks, CRTC page flipping (Write Mode 2 hot path) |
| **RAM device** | tests/ega_ram_device.h | Test harness: in-memory pixel buffer (no port I/O) |
| **GraphicsT\<D\>** | graphics_t.h | Templated high-level rasterizers (trapezoid, fillToRightEdge, fillSolidRect_aligned, fillParallelogramFromEdges) |
| **RasterPrimitives** | raster_primitives.h | Standalone scan-conversion (parallelogram/triangle filler) templated on a SpanWriter; uses `DDAStep16` edge walkers |
| **RenderGfx** | graphics.h | `typedef GraphicsT<EGA>` (hardware in prod, RAM-backed in unit tests) |

---

### 6. Key Numeric Types

All math is **16-bit fixed-point** (no FPU):

| Type | Format | Usage |
|---|---|---|
| `fixed12_4_t` | Q12.4 (16-bit) | Positions, dimensions, view offsets |
| `fixed28_4_t` | Q28.4 (32-bit) | Long-range positions (`Vector3L`), observer distances |
| `fixed2_14_t` | Q2.14 (16-bit) | High-precision rotation matrix elements |
| `fixed16_16_t` | Q16.16 (32-bit) | DDA edge stepping in rasterizers and horizon |
| `angle_t` | BRADS 0–65535 | Angles (full circle = 65536) |

---
### 7. Constraints

| Constraint | Consequence |
|---|---|
| CPU 8088 | Memory access, multiplications and divisions are slow, RAM is limited. Algorithms must be simple and efficient. |
| No FPU | Fixed-point arithmetics has to be used, preferably 16-bit arithmetic. |

### 8. Key Architectural Trade-offs

| Trade-off | Consequence |
|---|---|
| **Object-level painter's algorithm** | Correct for separated convex objects (cuboids); cannot handle interpenetrating geometry. |
| **Mostly no general polygon clipper** | Most objects rely on object-level culling + scan-conversion clipping; some specialized objects (e.g. `Mountain3D`) implement near-plane and screen-space clipping locally. |
| **Weak perspective for most geometry** | Single scale from center depth avoids per-vertex division; introduces slight distortion for very large/close objects. |
| **Dirty-rect background erase** | Avoids full-screen horizon redraw each frame, but requires 4 dirty-region buffers for 2-page ping-pong and forces full clear on pitch/roll changes. |
| **Compile-time Device dispatch** | Enables full inlining of span drawing (critical on 8086), but means the graphics backend is fixed at build time. |
| **Separate ground-surface pass** | Ensures ground never overdraws buildings, but ground and buildings cannot participate in the same depth sort. |