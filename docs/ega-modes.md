EGA/VGA “write modes” are the four behaviors selected by the Graphics Controller **Mode** register (GC index `0x05`, bits 0–1). They control how a CPU byte write to `A000:` becomes 4 planar writes (one per bitplane), and how it interacts with the **latches** and the GC logic (rotate/ALU/bitmask/set-reset).

Common pieces used by multiple modes
- **Planar memory**: one CPU byte corresponds to 8 pixels horizontally, but each pixel’s 4-bit color is split across 4 planes.
- **Map Mask** (Sequencer index `0x02`): selects which planes are actually written.
- **Latches**: reading video memory loads 4 internal 8-bit latches (one per plane). Many write modes combine CPU data with these latches.
- **Set/Reset** (GC `0x00`) + **Enable Set/Reset** (GC `0x01`): lets you force certain planes’ data to all-0 or all-1 before writing.
- **Data Rotate / ALU function** (GC `0x03`): optional 0–7 bit rotate + raster op (replace/AND/OR/XOR) against the latches.
- **Bit Mask** (GC `0x08`): per-bit (per-pixel) mask inside the destination byte.

## Write Mode 0 (mode bits = 0)
“Normal” CPU write with full GC pipeline.
- CPU byte is optionally **rotated** (GC `0x03`).
- For each plane:
  - If that plane’s **Enable Set/Reset** bit is 1, the plane’s data becomes `0x00` or `0xFF` based on **Set/Reset** (GC `0x00`).
  - Otherwise the plane’s data is the rotated CPU byte.
- That per-plane data is combined with the **latch** via the selected ALU op (replace/AND/OR/XOR).
- **Bit Mask** then controls which bits in the destination byte update (masked bits keep the latch value).
- Finally, **Map Mask** gates which planes actually get written.

Use it for: general drawing, masked pixel writes, most primitive rendering when you need per-byte control.

## Write Mode 1 (mode bits = 1)
“Write latches” (CPU data ignored).
- The CPU write byte is ignored.
- The contents of the **latches** are written back to memory (still subject to **Map Mask**).

Critical detail: latches only get loaded by a **prior read** from video memory (or some operations that load them). So a typical pattern is:
1) read source address (loads latches with source planes)
2) write destination address (writes those latches to dest)

Use it for: very fast VRAM-to-VRAM copies within EGA memory (bitblts) when addressing works out.

## Write Mode 2 (mode bits = 2)
“Color expand from CPU low nibble.”
- CPU bits 0–3 are treated as a 4-bit color value: one bit per plane.
- For each plane, that single bit expands to `0x00` (bit=0) or `0xFF` (bit=1) across all 8 pixels of the byte.
- Then ALU op + **Bit Mask** are applied against the **latches** similarly to mode 0, and **Map Mask** gates final writes.

Use it for: convenient solid fills or color expands without constructing planar bytes (or patterned fills when combined with Bit Mask / ALU). Note: every CPU byte write to planar VRAM affects 8 pixels horizontally in *all* write modes, so write mode 2 is not “8× fewer writes”; it mostly changes how the hardware derives per-plane data from the CPU byte.

## Write Mode 3 (mode bits = 3)
“CPU byte becomes a mask; color comes from Set/Reset.”
- The effective “source data” comes from **Set/Reset** (GC `0x00`) (i.e., a constant color: each plane is all-0 or all-1).
- The CPU byte is used as an additional **per-bit mask** (commonly after rotate), typically combined with the **Bit Mask** register, to decide which pixels within the byte are affected.
- Latches still provide the “keep” data for masked-off bits; **Map Mask** still gates which planes are written.

Use it for: drawing 1bpp sprites/glyphs in a single constant color very quickly (CPU provides coverage mask; Set/Reset provides color), classic for masked blits on planar hardware.