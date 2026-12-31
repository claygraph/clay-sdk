/**
 * @file clay_ext/clay_ext.hpp
 * @brief Canonical C++20 umbrella header for Clay Graph Host ABI 1.0 SDK.
 *
 * Serves as the single precompiled header (PCH) compilation target
 * (`clay_ext.hpp.pch`) for Clay Graph's extension builds. Includes the core
 * foundation wrappers and all canonical subsystem wrappers under `clay_ext/`.
 */
#pragma once

/* Core SDK Foundations */
#include "clay_ext/extension.hpp"
#include "clay_ext/json.hpp"
#include "clay_ext/math.hpp"
#include "clay_ext/result.hpp"
#include "clay_ext/variant.hpp"

/* Core Scene, Mesh, Spatial, Schema & Pipeline Subsystems */
#include "clay_ext/assets.hpp"
#include "clay_ext/commands.hpp"
#include "clay_ext/curves.hpp"
#include "clay_ext/jobs.hpp"
#include "clay_ext/mesh_edit.hpp"
#include "clay_ext/mesh_kernels.hpp"
#include "clay_ext/mesh_op.hpp"
#include "clay_ext/prim.hpp"
#include "clay_ext/profiler.hpp"
#include "clay_ext/scene.hpp"
#include "clay_ext/schema.hpp"
#include "clay_ext/spatial.hpp"
#include "clay_ext/timeline.hpp"

/* Interaction, UI, GPU Compute, Deformer, Render & Domain Subsystems */
#include "clay_ext/anim_modifier.hpp"
#include "clay_ext/deformer.hpp"
#include "clay_ext/gpu_compute.hpp"
#include "clay_ext/io.hpp"
#include "clay_ext/overlay.hpp"
#include "clay_ext/render_post.hpp"
#include "clay_ext/render_primitives.hpp"
#include "clay_ext/retarget.hpp"
#include "clay_ext/rig_solver.hpp"
#include "clay_ext/selection.hpp"
#include "clay_ext/shader.hpp"
#include "clay_ext/texturing.hpp"
#include "clay_ext/tools.hpp"
#include "clay_ext/ui.hpp"
#include "clay_ext/viewport_domain.hpp"
