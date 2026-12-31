# Clay Graph C++20 Extension SDK (`clay-sdk`)

[![CI](https://github.com/claygraph/clay-sdk/actions/workflows/ci.yml/badge.svg)](https://github.com/claygraph/clay-sdk/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

Public, zero-link C11 Host ABI (`include/clay_abi/`) and header-only C++20 RAII SDK (`include/clay_ext/`) for extending [Clay Graph](https://github.com/claygraph).

## Key Properties

- **Zero host link libraries:** Extensions never link against Clay Graph core binaries, OpenUSD, Vulkan SDK, or ImGui.
- **Canonical C11 Host ABI (1.0):** Distinct `ClayStatus` vs. `ClayBool`, universal `struct_size`, opaque generational handles, and `query_interface()` capability discovery across all 30 canonical interfaces.
- **Header-Only C++20 Foundations (`include/clay_ext/`):** Built-in `math.hpp`, `json.hpp`, `variant.hpp`, `result.hpp`, and single-PCH umbrella header `clay_ext.hpp` for ~1-2s incremental direct-compile rebuilds.
- **Live Shadow-DLL Hot-Reload:** Rebuild and transactionally hot-reload C++20 extensions and Vulkan 1.3 SPIR-V shaders without restarting Clay Graph.
- **Auto-Generated Agent Documentation:** Includes [`llms.txt`](llms.txt) and [`skills/clay-extension-author/SKILL.md`](skills/clay-extension-author/SKILL.md), generated directly from the shipping headers and template manifests.

## Canonical Host Interfaces (Host ABI 1.0 — 30 Interfaces)

Include `<clay_ext/clay_ext.hpp>` for all wrappers at once (or individual headers below):

| Interface ID | Headers | C API Struct | Capabilities |
| --- | --- | --- | --- |
| `clay.commands` | `clay_commands.h`, `commands.hpp` | `ClayCommandsApi` | Exact-contract command registration, dispatch, and structured undo/redo. |
| `clay.jobs` | `clay_jobs.h`, `jobs.hpp` | `ClayJobsApi` | Background worker jobs, cancellation, progress reporting, and main-thread handoff. |
| `clay.assets` | `clay_assets.h`, `assets.hpp` | `ClayAssetsApi` | Project/asset path resolution, typed USD substage import/export, and generic mesh-cache sample streaming. |
| `clay.timeline` | `clay_timeline.h`, `timeline.hpp` | `ClayTimelineApi` | Timeline playback, scrubbing, simulation substepping/discontinuity queries, and cache-bar reporting. |
| `clay.scene` | `clay_scene.h`, `scene.hpp` | `ClaySceneApi` | USD-backed scene hierarchy, transforms, bounds, attributes, primvars, relationships, materials, mesh snapshots, and undo transactions. |
| `clay.schema` | `clay_schema.h`, `schema.hpp` | `ClaySchemaApi` | Codeless USD schema consumers, USD binding consumers, inspector property metadata, property policies, schema categories, and applied API schema authoring. |
| `clay.prim` | `clay_prim.h`, `prim.hpp` | `ClayPrimApi` | Custom USD-backed prim types and timeline-aware scene domain evaluators. |
| `clay.curves` | `clay_curves.h`, `curves.hpp` | `ClayCurvesApi` | UsdGeomBasisCurves authoring, live curve edit sessions, curve rail sampling, and curve BVH / groom brush queries. |
| `clay.mesh_edit` | `clay_mesh_edit.h`, `mesh_edit.hpp` | `ClayMeshEditApi` | Live DynamicMesh edit sessions, topology and adjacency inspection, UVs, primvars, GeomSubsets, creases, and atomic PatchBuilder topology edits. |
| `clay.spatial` | `clay_spatial.h`, `spatial.hpp` | `ClaySpatialApi` | Multi-prim BVH acceleration, batched raycast / closest-point / sphere overlap queries, geodesics, surface sliding, and the host Symmetry Service. |
| `clay.mesh_kernels` | `clay_mesh_kernels.h`, `mesh_kernels.hpp` | `ClayMeshKernelsApi` | Strongly typed binary modeling and surface generation kernels. |
| `clay.mesh_op` | `clay_mesh_op.h`, `mesh_op.hpp` | `ClayMeshOpApi` | Async procedural mesh stack operators with primvar and revision dependencies. |
| `clay.selection` | `clay_selection.h`, `selection.hpp` | `ClaySelectionApi` | Object, component, strand, 2D canvas selection, active element, click-order, soft-selection, picking, snapshots, and 2D/3D selection sync. |
| `clay.tools` | `clay_tools.h`, `tools.hpp` | `ClayToolsApi` | Interactive 3D/2D tools, optional Brush Service, 3D/2D manipulators, transform gizmos, EditOperationHost, categories, hotkeys, and Shift+Drag hooks. |
| `clay.viewport_domain` | `clay_viewport_domain.h`, `viewport_domain.hpp` | `ClayViewportDomainApi` | Custom 2D/3D viewport domains, hosted canvas panels, built-in 2D pan/zoom camera transforms, 2D gizmos & snapping, and transient mesh/prim presentation overrides. |
| `clay.overlay` | `clay_overlay.h`, `overlay.hpp` | `ClayOverlayApi` | Immediate-mode, retained GPU, and GPU-buffer-driven viewport overlays, channels, hit proxies, and interaction regions. |
| `clay.ui` | `clay_ui.h`, `ui.hpp` | `ClayUiApi` | Themed UI panels, tables, 2D canvas draw lists, popups, multi-edit inspectors, action modals, menus, contextual/creation actions, notifications, and native file dialogs. |
| `clay.gpu_compute` | `clay_gpu_compute.h`, `gpu_compute.hpp` | `ClayGpuComputeApi` | Managed Vulkan compute buffers, 2D/3D images, samplers, pipelines, command batches, transfer commands, device capabilities, zero-copy scene mesh borrowing, and compute->render barrier handoff. |
| `clay.deformer` | `clay_deformer.h`, `deformer.hpp` | `ClayDeformerApi` | Stateful GPU/CPU deformer kernels, payload providers, bounds evaluators, arbitrary constraint-buffer dispatch, multi-prim collider DAG inputs, and multi-pass substep scheduling. |
| `clay.deformer.skel_data` | `clay_deformer.h`, `deformer.hpp` | `ClayDeformerSkelDataApi` | Explicit-context optional host USD skeleton skinning data provider (skin info, skeleton binding, shared pose buffers, and joint palettes; zero ambient TLS). |
| `clay.deformer.blendshape_data` | `clay_deformer.h`, `deformer.hpp` | `ClayDeformerBlendshapeDataApi` | Explicit-context optional host USD blendshape target and weight data provider (target delta packing, cache keys, dependency stamping, and weight evaluation; zero ambient TLS). |
| `clay.render_primitives` | `clay_render_primitives.h`, `render_primitives.hpp` | `ClayRenderPrimitivesApi` | GPU/CPU procedural render primitives. |
| `clay.shader` | `clay_shader.h`, `shader.hpp` | `ClayShaderApi` | Unified GLSL Surface, VFX/NPR, and Volume Shaders. |
| `clay.render_post` | `clay_render_post.h`, `render_post.hpp` | `ClayRenderPostApi` | GPU interactive viewport and CPU/GPU batch multi-AOV post-process passes. |
| `clay.rig_solver` | `clay_rig_solver.h`, `rig_solver.hpp` | `ClayRigSolverApi` | Stateful rig pose solvers and behavior functions. |
| `clay.retarget` | `clay_retarget.h`, `retarget.hpp` | `ClayRetargetApi` | Staged and stateful retarget modifiers. |
| `clay.anim_modifier` | `clay_anim_modifier.h`, `anim_modifier.hpp` | `ClayAnimModifierApi` | Animation Mixer modifiers. |
| `clay.io` | `clay_io.h`, `io.hpp` | `ClayIoApi` | Custom file format importers/exporters, studio asset URI resolvers, and pipeline lifecycle/QC hooks. |
| `clay.texturing` | `clay_texturing.h`, `texturing.hpp` | `ClayTexturingApi` | GPU/CPU procedural texture generators, mesh-to-texture bakers, image filters, material texture targets, and image I/O. |
| `clay.profiler` | `clay_profiler.h`, `profiler.hpp` | `ClayProfilerApi` | Host profiler scopes and performance counters. |

## Shipped Templates (`templates/` — 17 Templates)

- `command_extension` — Hot-reloadable C++20 extension registering an undoable scene command using clay.commands and clay.scene.
- `deformer_gpu` — GPU-accelerated Vulkan 1.3 compute wave deformer using DeformerSpec, clay_deformer.glsl, and zero-restart dynamic schemas.
- `gpu_compute_pass` — Vulkan 1.3 runtime GLSL compute pipeline, SSBO upload/dispatch/readback via clay.gpu_compute, and GPU deformer integration via clay.deformer.
- `mesh_operator` — Procedural C++20 mesh modifier inflating vertices along averaged face normals using clay.mesh_op and clay.schema.
- `custom_prim_evaluator` — Codeless USD typed prim, applied API schema, scene domain evaluator, USD property policy, relationship slot sync, and custom inspector view using clay.prim, clay.schema, and clay.ui.
- `rig_solver` — Native C++20 stateful rig pose solver and behavior function via clay.rig_solver.
- `retarget_modifier` — Native C++20 post-solve retarget modifier blending target joints toward rest pose via clay.retarget.
- `anim_modifier` — Stateful Animation Mixer modifier applying exponential joint damping via clay.anim_modifier.
- `panel_ui` — Hot-reloadable C++20 extension registering a dockable themed panel, menu item, and toast notifications via clay.ui.
- `viewport_domain_2d` — Custom interactive 2D canvas viewport domain using ClayCanvas2DCamera, 2D gizmos, grid/point snapping, cubic Bezier curves, filled polygons, and a domain-scoped 2D tool via clay.viewport_domain, clay.overlay, and clay.tools.
- `viewport_tool` — Interactive 3D viewport measurement tool with scene raycasting, tool options, and 3D overlays via clay.tools and clay.overlay.
- `io_format` — Hot-reloadable C++20 custom ASCII mesh format importer/exporter and pipeline validation hook via clay.io.
- `texture_generator` — Procedural C++20 texture generator and brightness/contrast filter via clay.texturing.
- `render_primitives` — Publishes procedural hair strands, point-sprite particles, GPU mesh instance batches, and 'VOL8' 2-level 8^3 sparse brick volumes via clay.render_primitives and clay.gpu_compute synchronized by clay.prim.
- `custom_shader` — Registers a Tier 1 unified OpenPBR surface shader with bindless 2D textures and grouped Material Inspector parameters via clay.shader and clay.gpu_compute.
- `render_aov` — GPU compute and CPU batch multi-AOV post-process pass (beauty, depth, and normal AOVs) via clay.render_post and clay.gpu_compute.
- `livelink_worker` — Asynchronous background worker with cooperative cancellation, progress reporting, and main-thread handoff via clay.jobs and clay.commands.

## Ecosystem Repositories

- [`claygraph/clay-plugins`](https://github.com/claygraph/clay-plugins) — Official open-source Clay Graph plugins built on the public SDK
- [`claygraph/clay-plugin-template`](https://github.com/claygraph/clay-plugin-template) — One-click GitHub repository template for new third-party extensions
- [`claygraph/actions`](https://github.com/claygraph/actions) — Reusable cross-platform GitHub Actions for building & validating extensions
- [`claygraph/clay-registry`](https://github.com/claygraph/clay-registry) — Community & official plugin catalog (`index.json`)

## Hermetic C++20 Toolchain Packs

Prebuilt self-contained Zig C++20 + Ninja + minimal CMake toolchain archives (`clay-toolchain-<platform>.zip` + `SHA256SUMS.txt`) are published under [GitHub Releases](https://github.com/claygraph/clay-sdk/releases) via [`.github/workflows/build_hermetic_toolchain.yml`](.github/workflows/build_hermetic_toolchain.yml) and installed automatically by Clay Graph's `ext.installToolchain` command.
