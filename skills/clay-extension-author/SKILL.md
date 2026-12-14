---
name: clay-extension-author
description: Write, compile, load, and live hot-reload native C++20 extensions and Vulkan SPIR-V deformers for Clay Graph using the public C11 Host ABI (v1.10) and MCP ext.* commands.
---

# Clay Graph C++20 Extension Authoring Skill

Use this skill whenever building native C++20 extensions for Clay Graph (custom MCP/UI commands, Vulkan SPIR-V GPU deformers, procedural mesh operators, rig pose solvers & C# behavior functions, retarget post-solve modifiers, or stateful Animation Mixer modifiers).

## Fast Loop (MCP Tools)

1. **Discover environment & ABI**: Call `ext.sdkInfo` to verify `sdkPath`, `abiMajor`/`abiMinor` (`1.10`), `supportedInterfaces` (17 interfaces), available templates (13), and local/hermetic C++20 toolchain availability. If no system compiler is installed, call `ext.installToolchain` to install the verified Hermetic C++20 Toolchain Pack.
2. **Search existing open-source plugins first**: Call `ext.searchRegistry` or `ext.inspectRemote` before writing from scratch; verify build provenance via `ext.verifyProvenance` and install packages via `ext.install` (third-party packages require explicit user trust approval).
3. **Scaffold or Fork**:
   - New extension: Call `ext.scaffold` with `id` (`vendor.my-ext`), `template` (`command_extension` | `deformer_gpu` | `mesh_operator` | `rig_solver` | `retarget_modifier` | `anim_modifier` | `panel_ui` | `viewport_tool` | `io_format` | `sim_solver` | `texture_generator` | `render_aov` | `livelink_worker`), and target `directory` (typically `<projectRoot>/Plugins/<name>`).
   - Customize an official MIT extension: Call `ext.forkOfficial` with `officialId` (`clay.deformer.twist`, `clay.mesh.subdivide_smooth`, `clay.rig.rbf_pose_driver`, `clay.retarget.ik_contact`, `clay.anim.spring_overlap`, `clay.anim.foot_lock`, `clay.rig.picker_ui`, `clay.tools.surface_placer`, `clay.io.ascii_mesh`, `clay.pipeline.qc_validator`, `clay.sim.xpbd_cloth`, `clay.texture.procedural_noise`, `clay.render.aov_post_example`, or `clay.livelink.osc_mocap`) and `projectRoot`.
4. **Edit C++20 / GLSL**:
   - Include ONLY `<clay_ext/*.hpp>` / `<clay_abi/*.h>` and the C++20 standard library. Never link `clay_core`, OpenUSD, or Vulkan SDK libraries.
   - Export via `CLAY_REGISTER_EXTENSION(MyExtensionClass)`.
   - For GPU deformers, place `.comp` shaders in `Shaders/` and list them under `SHADERS` in `CMakeLists.txt`; Clay Graph compiles them to SPIR-V automatically using its bundled `glslang`.
5. **Compile & Load**:
   - Call `ext.build` (`folder`, `configuration: "Release"`). Compiler errors return structured `{file, line, column, severity, message}` diagnostics.
   - First load: Call `ext.load` (`folder`, `scope: "project"`).
6. **Iterate with Live Shadow-DLL Hot-Reload**:
   - Edit C++ or `.comp` shader -> `ext.build` (never locked on Windows because `ExtensionHost` loads shadow copies) -> `ext.reload` (`id`).
   - Override `SerializeHotState()` / `DeserializeHotState()` on `clay::ext::Extension` to preserve runtime state across reloads.
   - Note: Editing codeless USD schemas in `Schemas/` sets `schemaChangedRequiresRestart: true` because OpenUSD's `UsdSchemaRegistry` freezes schemas at startup.

## Public Host Interfaces (v1.10)

| Interface | Header | Purpose |
| --- | --- | --- |
| `clay.commands.v1` | `<clay_ext/commands.hpp>` | Register exact-contract MCP/UI commands (closed schemas: `additionalProperties: false`, bounded numeric types) & invoke existing commands. |
| `clay.scene.v1` | `<clay_ext/scene.hpp>` | Generational `ClayPrimHandle` lookup, selection, primvars, and local transform read/write. |
| `clay.mesh.v1` | `<clay_ext/mesh.hpp>` | Zero-copy source mesh reads and dense vertex position writes. |
| `clay.schema.v1` | `<clay_ext/schema.hpp>` | Codeless USD schema consumer metadata, property descriptors, and `onApply` hooks. |
| `clay.deformer.v1` | `<clay_ext/deformer.hpp>` | Vulkan SPIR-V GPU compute kernels, payload providers, and analytical bounds evaluators. |
| `clay.overlay.v1` | `<clay_ext/overlay.hpp>` | Immediate-mode read-only viewport debug drawing. |
| `clay.mesh_op.v1` | `<clay_ext/mesh_op.hpp>` | Async procedural mesh operators with revision-token dependency tracking. |
| `clay.rig_solver.v1` | `<clay_ext/rig_solver.hpp>` | Stateful C# behavior functions + `RigPoseSolverRegistry` pose solvers. |
| `clay.retarget.v1` | `<clay_ext/retarget.hpp>` | Priority-ordered post-solve retarget modifiers. |
| `clay.anim_modifier.v1` | `<clay_ext/anim_modifier.hpp>` | Stateful/stateless Animation Mixer modifiers (`ClayTransform` local pose buffers). |
| `clay.ui.v1` | `<clay_ext/ui.hpp>` | Dockable panels, themed C widget builder, 2D interactive canvases, menus, actions, and notifications. |
| `clay.tools.v1` | `<clay_ext/tools.hpp>` | Interactive viewport tools, raycasting, tool options, and overlays. |
| `clay.io.v1` | `<clay_ext/io.hpp>` | Custom mesh formats, studio asset URI resolvers (`studio://`), and pipeline QC hooks. |
| `clay.sim_solver.v1` | `<clay_ext/sim_solver.hpp>` | Stateful frame-stepped cloth, hair/groom, and softbody simulation solvers. |
| `clay.texturing.v1` | `<clay_ext/texturing.hpp>` | Custom procedural texture generators, mesh-to-texture bakers, and image filters. |
| `clay.render.v1` | `<clay_ext/render.hpp>` | Custom batch render engines, viewport render delegates, and AOV post-process passes. |
| `clay.jobs.v1` | `<clay_ext/jobs.hpp>` | Background worker jobs, cancellation, progress, and safe main-thread handoff for Live-Link/ML. |

## CLI Reference

```bash
ClayGraph ext new acme.my-ext --template mesh_operator --dir ./Plugins/acme_my_ext --json
ClayGraph ext build ./Plugins/acme_my_ext --config Release --json
ClayGraph ext validate ./Plugins/acme_my_ext --json
ClayGraph ext compile-shader ./Shaders/custom.comp -o ./Shaders/compiled/custom.comp.spv
ClayGraph ext package ./Plugins/acme_my_ext --json
```
