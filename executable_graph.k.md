# ExecutableGraph Dashboard

## Queues

### inline (`inline`) — LOCKED: active entry entry_implement_work_r300_shader_vm_instruction_buffer_38102d83 (running)

- ▶ **r300_shader_vm_instruction_buffer** [running] [Advancing] — WorkNode `r300_shader_vm_instruction_buffer_38102d83`; QueueEntry `entry_implement_work_r300_shader_vm_instruction_buffer_38102d83`; priority 10; Session: Gracious Ibex Dumpling — `qemu/rust/hw/display/r300/src/draw/gpu_vs.rs`
  - approval was removed while running; re-approve the work to restore it

### subagent (`subagent`)

(empty)

## Works

### Work counts

- **captured:** 17
- **completed:** 121
- **in_progress:** 1

### Pending work

#### fix_piglit_glsl_shaders

- **ID:** `fix_piglit_glsl_shaders_96d339a1`
- **State:** captured

About 62 piglit GLSL and shader tests fail on the emulated R300 and pass on llvmpipe: glsl-1.10 (29), glsl-1.20 (8), shaders@glsl-* loops, derivatives, varyings, es2 compat, arb_fragment_program.

Target: operation `edit`; path `qemu/hw/display/r300/r300_us.c`

#### fix_piglit_texture_compression

- **ID:** `fix_piglit_texture_compression_18248312`
- **State:** captured

44 piglit compressed texture tests fail on the emulated R300 and pass on llvmpipe: s3tc (21), rgtc (9), bptc (7), latc (3), arb_texture_compression (3), 3dc (1). Some formats are not in R300 hardware.

Target: operation `edit`; path `qemu/hw/display/r300/r300_draw.c`

#### fix_piglit_texture_formats_float_rg_snorm_srgb

- **ID:** `fix_piglit_texture_formats_float_rg_snorm_srgb_374dc0b0`
- **State:** captured

45 piglit texture format tests fail on the emulated R300 and pass on llvmpipe: arb_texture_rg (19), arb_texture_float (9), ext_texture_snorm (7), ext_texture_srgb (6), oes float, bgra8888.

Target: operation `edit`; path `qemu/hw/display/r300/r300_us.c`

#### fix_piglit_texture_targets_and_pbo

- **ID:** `fix_piglit_texture_targets_and_pbo_09e08f04`
- **State:** captured

20 piglit tests fail on the emulated R300 and pass on llvmpipe: arb_texture_rectangle (8), arb_texture_cube_map (5), arb_pixel_buffer_object (7).

Target: operation `edit`; path `qemu/hw/display/r300/r300_draw.c`

#### fix_piglit_texwrap_formats_and_npot3d

- **ID:** `fix_piglit_texwrap_formats_and_npot3d_cc493cd7`
- **State:** captured

4 piglit texwrap tests still fail after the border fix: formats and formats bordercolor (R3_G3_B2, RGBA2 small formats) and 3d / 3d proj (NPOT 3D, LINEAR clamp to edge returns half values).

Target: operation `edit`; path `qemu/hw/display/r300/r300_draw.c`

#### glsl_memo_design

- **ID:** `glsl_memo_design_94f56a73`
- **State:** captured

Design caching of per-draw shader text so GLSL is built once per distinct state, not per draw. Output is a design and small works.

Target: operation `edit`; path `qemu/rust/hw/display/r300/src/draw/build.rs`; source files `qemu/rust/hw/display/r300/src/us.rs`, `qemu/rust/hw/display/r300/src/draw/gpu_vs.rs`, `r9700cdevice/rust/ppc-mac-gpu-dev/src/vulkan/draw.rs`, `qemu/rust/hw/display/r300/src/state.rs`

#### gpu_perf_script

- **ID:** `gpu_perf_script_afa16fac`
- **State:** captured

Add tools/gpu-perf.sh: boot a guest copy, run glxgears or OpenArena, perf-record QEMU and print CPU cost by family. A repeatable baseline for every GPU speed work.

Target: operation `create`; path `tools/gpu-perf.sh`; source files `tools/debian-guest.sh`

#### gpu_vs_flat_points_lines_design

- **ID:** `gpu_vs_flat_points_lines_design_59bf2943`
- **State:** captured

Design GPU vertex-path support for flat shading, points, lines, rectangle lists and two-sided colours, which now fall back to the CPU vertex program.

Target: operation `edit`; path `qemu/rust/hw/display/r300/src/draw/gpu_vs.rs`; source files `qemu/rust/hw/display/r300/src/draw/build.rs`, `qemu/rust/hw/display/r300/src/pvs.rs`, `r9700cdevice/rust/ppc-mac-gpu-dev/src/vulkan/draw.rs`

#### lazy_writeback_design

- **ID:** `lazy_writeback_design_b2153114`
- **State:** captured

Design lazy write-back of render targets to host VRAM: copy only when the CPU, DMA or scanout will read the range.

Target: operation `edit`; path `qemu/rust/hw/display/ppc_mac_gpu_dev/src/vulkan/batch.rs`; source files `r9700cdevice/rust/ppc-mac-gpu-dev/src/vulkan/cache.rs`, `r9700cdevice/rust/ppc-mac-gpu-dev/src/dev_ns/fn_gpu.rs`

#### pacing_model_design

- **ID:** `pacing_model_design_2590f5b6`
- **State:** captured

Design a cost model that paces the emulated card to real R300 speed once it is faster than the hardware: charge commands estimated cycles against the virtual clock.

Target: operation `edit`; path `qemu/rust/hw/display/ppc_mac_gpu_dev/src/dev_ns/fn_ppc_mac_gpu_3.rs`; source files `r9700cdevice/rust/ppc-mac-gpu-dev/src/dev_ns/fn_ppc_mac_gpu_4.rs`, `r9700cdevice/rust/ppc-mac-gpu-dev/src/dev_ns/fn_r200.rs`

#### piglit_drawarrays_fan_loop_over_65535_needs_r500

- **ID:** `piglit_drawarrays_fan_loop_over_65535_needs_r500_ac5fca8a`
- **State:** captured

6 piglit drawarrays tests (fan, polygon, line_loop at 100000 vertices) cannot pass on an R300 chip: Mesa splits at 65532 vertices and its source says fans and loops break.

Target: operation `edit`; path `qemu/hw/display/ppc_mac_gpu.c`

#### plan_r500_guest_gpu

- **ID:** `plan_r500_guest_gpu_79177c08`
- **State:** captured

Plan the R5xx (Radeon X1000) guest GPU for a Linux x86 guest and later x86 Mac OS X. Deferred; records findings and first steps so work can resume.

Target: operation `edit`; path `qemu/hw/display/ppc_mac_gpu.c`; source files `qemu/hw/display/r300/r300_pvs.c`, `qemu/hw/display/r300/r300_us.c`, `qemu/hw/display/ppc_mac_gpu_vulkan/src/draw.rs`, `tools/ppc-replay.c`

#### r300_shader_vm_instruction_buffer

- **ID:** `r300_shader_vm_instruction_buffer_38102d83`
- **State:** in_progress

Drop per-draw GLSL generation entirely: guest PVS/US program writes are mirrored into GPU buffers as they arrive, and fixed vertex and fragment VM shaders interpret them (draw_build ~205 us/draw today).

Target: operation `edit`; path `qemu/rust/hw/display/r300/src/draw/gpu_vs.rs`; source files `qemu/rust/hw/display/r300/src/draw/build.rs`, `qemu/rust/hw/display/r300/src/draw/assemble.rs`, `qemu/rust/hw/display/r300/src/draw/emit.rs`, `qemu/rust/hw/display/r300/src/draw/prof.rs`, `qemu/rust/hw/display/r300/src/pvs.rs`, `qemu/rust/hw/display/r300/src/pvs_glsl.rs`, `qemu/rust/hw/display/r300/src/us.rs`, `qemu/rust/hw/display/ppc_mac_gpu_dev/src/vulkan/draw.rs`

#### ring_bulk_dword_fetch

- **ID:** `ring_bulk_dword_fetch_454f0e04`
- **State:** captured

Read the command-ring dwords in page-sized runs instead of one GART translate plus one guest read per dword.

Target: operation `edit`; path `qemu/rust/hw/display/ppc_mac_gpu_dev/src/dev_ns/fn_ppc_mac_gpu_2.rs`; source files `r9700cdevice/rust/ppc-mac-gpu-dev/src/qemu.rs`, `r9700cdevice/rust/ppc-mac-gpu-dev/src/dev_ns/fn_ppc_mac_gpu_1.rs`

#### ring_worker_thread_design

- **ID:** `ring_worker_thread_design_edb40d5c`
- **State:** captured

Design a real asynchronous command ring: a GPU thread that processes PM4 while the guest CPU keeps running. Output is a design and small follow-up works.

Target: operation `edit`; path `qemu/rust/hw/display/ppc_mac_gpu_dev/src/dev_ns/fn_ppc_mac_gpu_3.rs`; source files `r9700cdevice/rust/ppc-mac-gpu-dev/src/dev_ns/fn_ppc_mac_gpu_2.rs`, `r9700cdevice/rust/ppc-mac-gpu-dev/src/dev_ns/fn_ppc_mac_gpu_4.rs`, `r9700cdevice/rust/ppc-mac-gpu-dev/src/dev_ns/types_gpu.rs`

#### scanout_dirty_tracking_design

- **ID:** `scanout_dirty_tracking_design_af3ea0c4`
- **State:** captured

Design cheaper scanout: partial display updates instead of console_update_full each frame, and no CPU conversion for 16 and 8 bpp. Needs a GTK-display measurement first.

Target: operation `edit`; path `qemu/rust/hw/display/ppc_mac_gpu_dev/src/dev_ns/fn_ppc_mac_gpu_1.rs`; source files `r9700cdevice/rust/ppc-mac-gpu-dev/src/qemu.rs`

#### texture_key_page_gen

- **ID:** `texture_key_page_gen_9d7cbfe6`
- **State:** captured

Key VRAM-resident rebuilt textures on the page write-generation instead of hashing all their bytes on every draw.

Target: operation `edit`; path `qemu/rust/hw/display/ppc_mac_gpu_dev/src/vulkan/tex.rs`; source files `r9700cdevice/rust/ppc-mac-gpu-dev/src/vulkan/cache.rs`, `r9700cdevice/rust/ppc-mac-gpu-dev/src/vulkan/draw.rs`

#### vertex_fetch_page_cache

- **ID:** `vertex_fetch_page_cache_d8661cb1`
- **State:** captured

Cache the last translated page in the R300 read callback so each vertex attribute read stops revalidating the GART entry and walking QEMU's address space.

Target: operation `edit`; path `qemu/rust/hw/display/ppc_mac_gpu_dev/src/dev_ns/fn_gpu.rs`; source files `r9700cdevice/rust/ppc-mac-gpu-dev/src/dev_ns/fn_r300_1.rs`, `r9700cdevice/rust/ppc-mac-gpu-dev/src/qemu.rs`, `qemu/rust/hw/display/r300/src/draw/fetch.rs`

## Mindmaps

- **Mindmaps:** 5
- **Nodes:** 54
