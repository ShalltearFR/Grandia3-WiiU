/* Diagnostic COP1 helpers: mirror the current Open Skies EE floating-point
 * policy, not a cycle-accurate or bit-exact model of the PS2 FPU. */
#pragma once
#include <float.h>
#include <math.h>
#include <string.h>
#if FLT_RADIX != 2 || FLT_MANT_DIG != 24 || FLT_MAX_EXP != 128
#error This diagnostic requires binary32 float
#endif
_Static_assert(sizeof(float) == sizeof(uint32_t), "binary32 storage");
static inline float g3_fpu_from_bits(uint32_t u) { float f; memcpy(&f, &u, sizeof f); return f; }
static inline uint32_t g3_fpu_bits(float f) { uint32_t u; memcpy(&u, &f, sizeof u); return u; }
static inline float fpu_clamp(float f) {
    uint32_t u = g3_fpu_bits(f);
    if ((u & 0x7f800000u) == 0x7f800000u)
        return g3_fpu_from_bits((u & 0x80000000u) | 0x7f7fffffu);
    return f;
}
static inline float fpu_in(float f) { return fpu_clamp(f); }
static inline float fpu_add(float a, float b) { return fpu_clamp(fpu_in(a) + fpu_in(b)); }
static inline float fpu_sub(float a, float b) { return fpu_clamp(fpu_in(a) - fpu_in(b)); }
static inline float fpu_mul(float a, float b) { return fpu_clamp(fpu_in(a) * fpu_in(b)); }
static inline float fpu_div(EEContext* c, float a, float b) {
    (void)c;
    if (b == 0.0f)
        return g3_fpu_from_bits(((g3_fpu_bits(a) ^ g3_fpu_bits(b)) & 0x80000000u) | 0x7f7fffffu);
    return fpu_clamp(fpu_in(a) / fpu_in(b));
}
static inline float fpu_sqrt(EEContext* c, float a) { (void)c; return sqrtf(fabsf(fpu_in(a))); }
static inline float fpu_rsqrt(EEContext* c, float a, float b) { return fpu_div(c, a, fpu_sqrt(c, b)); }
static inline int32_t fpu_cvtw(float f) {
    const uint32_t u = g3_fpu_bits(f);
    if ((u & 0x7f800000u) <= 0x4e800000u) return (int32_t)f;
    return (u & 0x80000000u) ? INT32_MIN : INT32_MAX;
}
static inline float fpu_max(float a, float b) { return a > b ? a : b; }
static inline float fpu_min(float a, float b) { return a < b ? a : b; }
