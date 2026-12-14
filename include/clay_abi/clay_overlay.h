/**
 * @file clay_abi/clay_overlay.h
 * @brief Read-only immediate-mode viewport debug draw ("clay.overlay.v1").
 *
 * Licensed under the MIT License.
 */
#ifndef CLAY_ABI_CLAY_OVERLAY_H
#define CLAY_ABI_CLAY_OVERLAY_H

#include "clay_abi/clay_abi.h"

#define CLAY_OVERLAY_INTERFACE_ID "clay.overlay.v1"
#define CLAY_OVERLAY_INTERFACE_VERSION 1u

CLAY_ABI_BEGIN_DECLS

typedef struct ClayOverlayDrawer {
    uint32_t struct_size;
    void* host_ctx;

    void (CLAY_EXT_CALL *line)(void* host_ctx, ClayVec3 a, ClayVec3 b, ClayVec4 rgba, float thickness);
    void (CLAY_EXT_CALL *point)(void* host_ctx, ClayVec3 p, ClayVec4 rgba, float size_px);
    void (CLAY_EXT_CALL *sphere)(void* host_ctx, ClayVec3 center, float radius, ClayVec4 rgba, float thickness);
    void (CLAY_EXT_CALL *box)(void* host_ctx, ClayVec3 min_pt, ClayVec3 max_pt, ClayVec4 rgba, float thickness);
    void (CLAY_EXT_CALL *text)(void* host_ctx, ClayVec3 world_pos, ClayStringView utf8_text, ClayVec4 rgba);
} ClayOverlayDrawer;

typedef struct ClayOverlayProviderDesc {
    uint32_t struct_size;
    const char* provider_id;
    const char* consumer_type_id; /* Schema/component type_id to draw for */
    void* user_data;
    void (CLAY_EXT_CALL *draw)(
        void* user_data,
        const char* host_prim_path,
        const ClayOverlayDrawer* drawer);
} ClayOverlayProviderDesc;

typedef struct ClayOverlayApiV1 {
    uint32_t struct_size;
    uint32_t version;

    int32_t (CLAY_EXT_CALL *register_provider)(
        ClayOwnerToken owner,
        const ClayOverlayProviderDesc* desc,
        ClayErrorBuffer* out_error);
} ClayOverlayApiV1;

CLAY_ABI_END_DECLS

#endif /* CLAY_ABI_CLAY_OVERLAY_H */
