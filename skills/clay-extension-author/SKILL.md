---
name: clay-extension-author
description: Write, compile, load, and live hot-reload native C++20 extensions and Vulkan SPIR-V deformers for Clay Graph using the public C11 Host ABI (v1.4) and MCP ext.* commands.
---

# Clay Graph C++20 Extension Authoring Skill

Use this skill whenever building native C++20 extensions for Clay Graph (custom MCP/UI commands, Vulkan SPIR-V GPU deformers, procedural mesh operators, rig pose solvers & C# behavior functions, retarget post-solve modifiers, or stateful Animation Mixer modifiers).

## Fast Loop (MCP Tools)

1. **Discover environment & ABI**: Call `ext.sdkInfo` to verify `sdkPath`, `abiMajor`/`abiMinor` (`1.4`), `supportedInterfaces`, available templates, and local C++ toolchain availability.
2. **Read `llms.txt`**: Read `<sdkPath>/llms.txt` for exact header names and code recipes.
3. **Scaffold or Fork**:
   - New extension: Call `ext.scaffold` with `id` (`vendor.my-ext`), `template` (`command_extension` | `deformer_gpu` | `mesh_operator` | `rig_solver` | `retarget_modifier` | `anim_modifier`), and target `directory` (typically `<projectRoot>/Plugins/<name>`).
   - Customize an official MIT extension: Call `ext.forkOfficial` with `officialId` (`clay.deformer.twist`, `clay.mesh.subdivide_smooth`, `clay.rig.rbf_pose_driver`, `clay.retarget.ik_contact`, `clay.anim.spring_overlap`, or `clay.anim.foot_lock`) and `projectRoot`.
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

## Public Host Interfaces (v1.4)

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

## CLI Reference

```bash
ClayGraph ext new acme.my-ext --template mesh_operator --dir ./Plugins/acme_my_ext --json
ClayGraph ext build ./Plugins/acme_my_ext --config Release --json
ClayGraph ext validate ./Plugins/acme_my_ext --json
ClayGraph ext compile-shader ./Shaders/custom.comp -o ./Shaders/compiled/custom.comp.spv
ClayGraph ext package ./Plugins/acme_my_ext --json
```
