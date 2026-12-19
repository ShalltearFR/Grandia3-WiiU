/* Explicit bit-pattern oracle for the Open Skies COP1 helper policy. */
#include "g3_ee_portable.h"
#include "g3_ee_fpu.h"
#include "ee_fpu_cases.h"

#define Z 0x00000000u
#define NZ 0x80000000u
#define ONE 0x3f800000u
#define TWO 0x40000000u
#define THREE 0x40400000u
#define FOUR 0x40800000u
#define SIX 0x40c00000u
#define NEG2 0xc0000000u
#define MAXF 0x7f7fffffu
#define NMAXF 0xff7fffffu
#define PINF 0x7f800000u
#define QNAN 0x7fc12345u

typedef struct {
    unsigned op;
    uint32_t a, b, acc, result;
} FpuVector;

/* Expected values are independently specified as IEEE binary32 bits or raw
 * integer bits. Comparison results are 0/1; transfers retain exact bits. */
static const FpuVector vectors[] = {
    {G3_FPU_ADD, TWO, THREE, Z, 0x40a00000u},
    {G3_FPU_ADD, MAXF, MAXF, Z, MAXF},
    {G3_FPU_ADD, PINF, Z, Z, MAXF},
    {G3_FPU_ADD, QNAN, Z, Z, MAXF},
    {G3_FPU_SUB, TWO, THREE, Z, 0xbf800000u},
    {G3_FPU_SUB, NMAXF, MAXF, Z, NMAXF},
    {G3_FPU_MUL, NEG2, THREE, Z, 0xc0c00000u},
    {G3_FPU_MUL, MAXF, TWO, Z, MAXF},
    {G3_FPU_MUL, NZ, TWO, Z, NZ},
    {G3_FPU_DIV, SIX, THREE, Z, TWO},
    {G3_FPU_DIV, TWO, Z, Z, MAXF},
    {G3_FPU_DIV, TWO, NZ, Z, NMAXF},
    {G3_FPU_DIV, NEG2, NZ, Z, MAXF},
    {G3_FPU_DIV, Z, Z, Z, MAXF},
    {G3_FPU_SQRT, Z, 0xc0800000u, Z, TWO},
    {G3_FPU_SQRT, Z, NZ, Z, Z},
    {G3_FPU_ABS, NEG2, Z, Z, TWO},
    {G3_FPU_ABS, NZ, Z, Z, Z},
    {G3_FPU_ABS, 0xffc12345u, Z, Z, QNAN},
    {G3_FPU_MOV, QNAN, Z, Z, QNAN},
    {G3_FPU_MOV, NZ, Z, Z, NZ},
    {G3_FPU_NEG, TWO, Z, Z, NEG2},
    {G3_FPU_NEG, NZ, Z, Z, Z},
    {G3_FPU_RSQRT, SIX, FOUR, Z, THREE},
    {G3_FPU_RSQRT, NEG2, Z, Z, NMAXF},
    {G3_FPU_ADDA, TWO, THREE, ONE, 0x40a00000u},
    {G3_FPU_SUBA, THREE, TWO, Z, ONE},
    {G3_FPU_MULA, NEG2, THREE, Z, 0xc0c00000u},
    {G3_FPU_MADD, TWO, THREE, ONE, 0x40e00000u},
    {G3_FPU_MSUB, TWO, THREE, ONE, 0xc0a00000u},
    {G3_FPU_MADDA, TWO, THREE, ONE, 0x40e00000u},
    {G3_FPU_MSUBA, TWO, THREE, ONE, 0xc0a00000u},
    {G3_FPU_CVTW, 0x40700000u, Z, Z, 3u},
    {G3_FPU_CVTW, 0xc0700000u, Z, Z, 0xfffffffdu},
    {G3_FPU_CVTW, 0x4effffffu, Z, Z, 0x7fffff80u},
    {G3_FPU_CVTW, 0x4f000000u, Z, Z, 0x7fffffffu},
    {G3_FPU_CVTW, 0xcf000000u, Z, Z, 0x80000000u},
    {G3_FPU_CVTW, NMAXF, Z, Z, 0x80000000u},
    {G3_FPU_CVTW, QNAN, Z, Z, 0x7fffffffu},
    {G3_FPU_CVTS, 3u, Z, Z, THREE},
    {G3_FPU_CVTS, 0xfffffffeu, Z, Z, NEG2},
    {G3_FPU_CVTS, 0x80000000u, Z, Z, 0xcf000000u},
    {G3_FPU_MAX, NEG2, THREE, Z, THREE},
    {G3_FPU_MAX, Z, NZ, Z, NZ},
    {G3_FPU_MIN, NEG2, THREE, Z, NEG2},
    {G3_FPU_MIN, NZ, Z, Z, Z},
    {G3_FPU_CF, ONE, ONE, Z, 0u},
    {G3_FPU_CEQ, ONE, ONE, Z, 1u},
    {G3_FPU_CEQ, Z, NZ, Z, 1u},
    {G3_FPU_CEQ, ONE, TWO, Z, 0u},
    {G3_FPU_CLT, NEG2, ONE, Z, 1u},
    {G3_FPU_CLT, ONE, NEG2, Z, 0u},
    {G3_FPU_CLE, ONE, ONE, Z, 1u},
    {G3_FPU_CLE, TWO, ONE, Z, 0u},
    {G3_FPU_MFC, NEG2, Z, Z, NEG2},
    {G3_FPU_MFC, QNAN, Z, Z, QNAN},
    {G3_FPU_MFC_ZERO, NEG2, Z, Z, Z},
    {G3_FPU_MTC, TWO, Z, Z, 0xdeadbeefu},
    {G3_FPU_MTC_ZERO, TWO, Z, Z, Z},
    {G3_FPU_LWC, TWO, Z, Z, QNAN},
    {G3_FPU_SWC, NEG2, Z, Z, NEG2},
};

static unsigned run_vector(const FpuVector* v) {
    EEContext c = {0};
    c.fpr[1].u = v->a;
    c.fpr[2].u = v->b;
    c.fpr[3].u = 0x12345678u;
    c.facc = g3_fpu_from_bits(v->acc);
    /* Invert the expected comparison result to catch a missed write. */
    c.fcond = v->result == 1u ? 0u : 1u;
    g3_r128_set64(&c.r[4], 0, UINT64_C(0xaabbccdddeadbeef));
    g3_r128_set64(&c.r[4], 1, UINT64_C(0x0123456789abcdef));
    g3_r128_set64(&c.r[5], 0, 32u);
    EEContext expected = c;
    uint32_t memory = QNAN;
    ee_wr8(34, 0xa5); ee_wr32(35, memory); ee_wr8(39, 0x5a);
    switch (v->op) {
    case G3_FPU_ADDA: case G3_FPU_SUBA: case G3_FPU_MULA:
    case G3_FPU_MADDA: case G3_FPU_MSUBA:
        expected.facc = g3_fpu_from_bits(v->result); break;
    case G3_FPU_CF: case G3_FPU_CEQ: case G3_FPU_CLT: case G3_FPU_CLE:
        expected.fcond = v->result; break;
    case G3_FPU_MFC:
        g3_r128_set64(&expected.r[4], 0,
            (uint64_t)v->result | ((v->result & 0x80000000u) ? UINT64_C(0xffffffff00000000) : 0));
        break;
    case G3_FPU_MFC_ZERO: break;
    case G3_FPU_MTC: case G3_FPU_MTC_ZERO:
        expected.fpr[1].u = v->result; break;
    case G3_FPU_SWC: memory = v->result; break;
    default: expected.fpr[3].u = v->result; break;
    }
    g3_ee_fpu_generated(&c, v->op);
    unsigned fail = 0;
    for (unsigned i = 0; i < 32; ++i)
        if (c.fpr[i].u != expected.fpr[i].u) fail |= 1u;
    if (g3_fpu_bits(c.facc) != g3_fpu_bits(expected.facc)) fail |= 2u;
    if (c.fcond != expected.fcond) fail |= 4u;
    if (memcmp(c.r, expected.r, sizeof c.r) || memcmp(&c.scratch, &expected.scratch, sizeof c.scratch)) fail |= 8u;
    if (ee_rd8(34) != 0xa5 || ee_rd8(39) != 0x5a) fail |= 16u;
    for (unsigned i = 0; i < 4; ++i)
        if (ee_rd8(35+i) != (uint8_t)(memory >> (8*i))) fail |= 16u;
    return fail;
}

unsigned g3_ee_fpu_selftest(void) {
    unsigned fail = 0;
    uint32_t covered = 0;
    for (unsigned i = 0; i < sizeof vectors / sizeof vectors[0]; ++i) {
        fail |= run_vector(&vectors[i]);
        covered |= UINT32_C(1) << vectors[i].op;
    }
    if (covered != (UINT32_C(1) << G3_FPU_COUNT) - 1u) fail |= 32u;
    /* Exactly representable integer operands/results, independent integer
     * arithmetic oracle: no reliance on a host FPU arithmetic reference. */
    for (int32_t i = -128; i < 128; ++i) {
        const int32_t j = 63 - i;
        FpuVector v = {G3_FPU_ADD, g3_fpu_bits((float)i), g3_fpu_bits((float)j), Z, g3_fpu_bits((float)(i+j))};
        fail |= run_vector(&v);
        v.op = G3_FPU_SUB; v.result = g3_fpu_bits((float)(i-j)); fail |= run_vector(&v);
        v.op = G3_FPU_MUL; v.result = g3_fpu_bits((float)(i*j)); fail |= run_vector(&v);
    }
    return fail;
}
