# Clay Graph C++20 Extension SDK (`clay-sdk`)

[![CI](https://github.com/claygraph/clay-sdk/actions/workflows/ci.yml/badge.svg)](https://github.com/claygraph/clay-sdk/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

Public, MIT-licensed, zero-link C11 Host ABI (`include/clay_abi/`) and header-only C++20 RAII SDK (`include/clay_ext/`) for extending [Clay Graph](https://github.com/claygraph).

## Key Properties

- **Zero host link libraries:** Extensions never link against Clay Graph core binaries, OpenUSD, Vulkan SDK, or ImGui.
- **Stable C11 Host ABI (`v1.10`):** Versioned POD structs, opaque generational handles, and `query_interface()` capability discovery across all 17 interfaces.
- **Live Shadow-DLL Hot-Reload:** Rebuild and hot-reload C++20 extensions and Vulkan SPIR-V compute deformers without restarting Clay Graph.
- **Agent-First Documentation:** Includes [`llms.txt`](llms.txt) and [`skills/clay-extension-author/SKILL.md`](skills/clay-extension-author/SKILL.md).

## Public Host Interfaces (`v1.10`)

| Interface ID | ABI Minor | Headers | Capabilities |
| --- | --- | --- | --- |
| `clay.commands.v1` | `1.0` | `clay_commands.h`, `commands.hpp` | Exact-contract MCP/UI commands & command dispatch |
| `clay.scene.v1` | `1.0` | `clay_scene.h`, `scene.hpp` | Generational prim handles, selection, transforms, primvars |
| `clay.mesh.v1` | `1.0` | `clay_mesh.h`, `mesh.hpp` | Zero-copy source mesh reads & dense position updates |
| `clay.schema.v1` | `1.0` | `clay_schema.h`, `schema.hpp` | Codeless USD schemas, property descriptors, `onApply` hooks |
| `clay.deformer.v1` | `1.0` | `clay_deformer.h`, `deformer.hpp` | Vulkan SPIR-V GPU compute kernels, payload providers, bounds |
| `clay.overlay.v1` | `1.0` | `clay_overlay.h`, `overlay.hpp` | Immediate-mode read-only viewport debug drawing |
| `clay.mesh_op.v1` | `1.1` | `clay_mesh_op.h`, `mesh_op.hpp` | Async procedural mesh operators & dependency tracking |
| `clay.rig_solver.v1` | `1.2` | `clay_rig_solver.h`, `rig_solver.hpp` | Native C# behavior functions & rig pose solvers |
| `clay.retarget.v1` | `1.3` | `clay_retarget.h`, `retarget.hpp` | Priority-ordered post-solve retarget modifiers |
| `clay.anim_modifier.v1` | `1.4` | `clay_anim_modifier.h`, `anim_modifier.hpp` | Stateful & stateless Animation Mixer modifiers |
| `clay.ui.v1` | `1.5` | `clay_ui.h`, `ui.hpp` | Pure C themed widget builder, 2D canvas, dockable panels, menus, actions |
| `clay.tools.v1` | `1.6` | `clay_tools.h`, `tools.hpp` | Interactive viewport tools, raycasting, live options, 3D overlays |
| `clay.io.v1` | `1.7` | `clay_io.h`, `io.hpp` | Custom mesh formats, studio asset URI resolvers, QC pipeline hooks |
| `clay.sim_solver.v1` | `1.8` | `clay_sim_solver.h`, `sim_solver.hpp` | Stateful frame-stepped cloth, hair/groom, and softbody solvers |
| `clay.texturing.v1` | `1.9` | `clay_texturing.h`, `texturing.hpp` | Procedural texture generators, UV mesh bakers, and image filters |
| `clay.render.v1` | `1.10` | `clay_render.h`, `render.hpp` | AOV post-process passes, custom batch engines & viewport renderers |
| `clay.jobs.v1` | `1.10` | `clay_jobs.h`, `jobs.hpp` | Background workers, cancellation, progress & safe main-thread handoff |

## Shipped Templates (`templates/` — 13 Templates)

- `command_extension` — Exact-contract MCP/UI command with hot-reload state preservation
- `deformer_gpu` — Vulkan SPIR-V compute deformer + analytical bounds + codeless USD schema
- `mesh_operator` — Procedural mesh operator (`clay.mesh_op.v1`)
- `rig_solver` — Native C# behavior function & rig pose solver (`clay.rig_solver.v1`)
- `retarget_modifier` — Post-solve retarget modifier (`clay.retarget.v1`)
- `anim_modifier` — Stateful Animation Mixer modifier (`clay.anim_modifier.v1`)
- `panel_ui` — Dockable custom UI panel & themed widget builder (`clay.ui.v1`)
- `viewport_tool` — Interactive raycast viewport tool & 3D overlay (`clay.tools.v1`)
- `io_format` — Custom mesh format, URI resolver & QC pipeline hook (`clay.io.v1`)
- `sim_solver` — Frame-stepped cloth/hair/softbody simulation solver (`clay.sim_solver.v1`)
- `texture_generator` — Procedural texture generator & image filter (`clay.texturing.v1`)
- `render_aov` — Render AOV post-process pass (`clay.render.v1`)
- `livelink_worker` — Background Live-Link worker & main-thread handoff (`clay.jobs.v1`)

## Ecosystem Repositories

- [`claygraph/clay-plugins`](https://github.com/claygraph/clay-plugins) — 14 Official MIT open-source plugins across all Clay Graph DCC domains
- [`claygraph/clay-plugin-template`](https://github.com/claygraph/clay-plugin-template) — One-click GitHub repository template for new third-party extensions
- [`claygraph/actions`](https://github.com/claygraph/actions) — Reusable cross-platform GitHub Actions for building & validating extensions
- [`claygraph/clay-registry`](https://github.com/claygraph/clay-registry) — Community & official plugin catalog (`index.json`)
