# Grandia III: Open Skies – Wii U bring-up

**Status: v0.0.1-alpha, diagnostic only.** Upstream baseline: [a11695f](https://github.com/GranasSabre/Grandia3-OpenSkies/commit/a11695f60f18bcb746fcca4273be596429847b23), MIT. Preserve the upstream LICENSE and notices. No game assets or generated game code are distributed here.

The first milestone is not a playable port. It is an isolated native Wii U executable exercising actual IOP RAM helpers plus little-endian primitives. Scalar EE/IOP RAM paths and the EE ELF program headers are made host-independent; the 128-bit register layout and other direct guest-memory accesses remain incompatible with big-endian hosts. Do not try to link the complete runtime yet.

## Build and test

From the repository root, after applying the scalar changes:

```sh
bash tools/test_wiiu_host.sh
bash tools/build_wiiu.sh
```

The second command requires devkitPPC/WUT and the Wii U CMake wrapper (devkitPro `wiiu-dev`). See [devkitPro's application example](https://github.com/devkitPro/wiiu-examples/tree/master/templates/application). It builds only the standalone diagnostic, not the game. If using a devkitPro container, mount the repository read/write and invoke the same script from its root.

For Aroma, copy the produced `grandia3_wiiu_probe.wuhb` to `sd:/wiiu/apps/grandia3/`. Launch it; the console should report big-endian, 32-bit pointers, endian helpers PASS and IOP memory PASS. Photograph any failure mask. HOME exits the application. No ISO is needed for this milestone. The WUT build and console execution are not verified yet.

## Roadmap

- M1: compile the diagnostic with WUT and test on hardware. Check both memory tests and HOME exit.
- M2: replace `r128` union cross-width aliasing in EE helpers and generated code with explicit guest lane accessors. Implement 128-bit guest memory access, scalar SSE reference operations, and cross-endian differential tests against x86-64. Audit DMA/GIF/VIF/SPU2/IOP structs and ELF/IRX loaders. Do not globally swap guest RAM.
- M3: implement PowerPC cooperative context switch (ABI, stack alignment, saved GPR/FPR, LR/CR), events/threads/atomics and file APIs with WUT. Audit pointer width and 64-bit atomics. Build EE/IOP/VU generated code from the user's own US disc images.
- M4: software GS framebuffer presentation via GX2, AX audio and VPAD/KPAD. Add ISO reads that support >4 GiB offsets and split files if FAT32 requires it. Preserve translation and save paths.
- M5: native GX2 renderer with GS blending/depth/feedback semantics; differential frame captures vs software reference. Profile VU and GS threads before selecting CPU affinity. Target native PS2 resolution, 30 fps as a goal only; no FPS guarantee.

Keep Windows and Android behavior unchanged and run their regressions before merging common runtime changes. The initial scalar helper implementation prioritizes correctness and is not benchmarked on Wii U.
