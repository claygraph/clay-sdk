/**
 * @file clay/native.h
 * @brief Tiny public C ABI helpers for Clay Graph project plugins.
 *
 * Native libraries export ordinary C functions. Managed Runtime or Scripting
 * source calls them with DllImport("<package-id>"). Clay Graph contributes no
 * C++ object model, allocator, registry, or link library at this boundary.
 */
#ifndef CLAY_NATIVE_H
#define CLAY_NATIVE_H

#if defined(__cplusplus)
#define CLAY_NATIVE_EXTERN extern "C"
#else
#define CLAY_NATIVE_EXTERN extern
#endif

#if defined(_WIN32)
#define CLAY_NATIVE_EXPORT CLAY_NATIVE_EXTERN __declspec(dllexport)
#define CLAY_NATIVE_CALL __cdecl
#else
#define CLAY_NATIVE_EXPORT CLAY_NATIVE_EXTERN __attribute__((visibility("default")))
#define CLAY_NATIVE_CALL
#endif

#endif /* CLAY_NATIVE_H */
