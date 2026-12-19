/* Exercise the generated C ABI, including actual LQ/SQ and MMI call shapes. */
#include "g3_ee_portable.h"
#include <stddef.h>
#include <string.h>

_Static_assert(sizeof(r128) == 16, "guest register size");
_Static_assert(_Alignof(r128) == 16, "guest register alignment");
static uint8_t ram[128];
static unsigned bad_address;

void ee_rd128(uint32_t address, r128* out) {
    address &= ~UINT32_C(15);
    if (address > sizeof ram - 16u) {
        ++bad_address;
        memset(out, 0, sizeof *out);
        return;
    }
    *out = g3_r128_load(ram + address);
}
void ee_wr128(uint32_t address, const r128* value) {
    address &= ~UINT32_C(15);
    if (address > sizeof ram - 16u) { ++bad_address; return; }
    g3_r128_store(ram + address, *value);
}

/* Match the upstream scalar access alignment policy: 8/16/32-bit
 * accesses retain their address, 64-bit accesses align down to 8 bytes. */
static int ram_range(uint32_t address, unsigned width) {
    if (address <= sizeof ram - width) return 1;
    ++bad_address;
    return 0;
}
uint8_t ee_rd8(uint32_t a) { return ram_range(a, 1) ? ram[a] : 0; }
uint16_t ee_rd16(uint32_t a) { return ram_range(a, 2) ? g3_load_le16(ram+a) : 0; }
uint32_t ee_rd32(uint32_t a) { return ram_range(a, 4) ? g3_load_le32(ram+a) : 0; }
uint64_t ee_rd64(uint32_t a) {
    a &= ~UINT32_C(7);
    return ram_range(a, 8) ? g3_load_le64(ram+a) : 0;
}
void ee_wr8(uint32_t a, uint8_t v) { if (ram_range(a, 1)) ram[a] = v; }
void ee_wr16(uint32_t a, uint16_t v) { if (ram_range(a, 2)) g3_store_le16(ram+a,v); }
void ee_wr32(uint32_t a, uint32_t v) { if (ram_range(a, 4)) g3_store_le32(ram+a,v); }
void ee_wr64(uint32_t a, uint64_t v) {
    a &= ~UINT32_C(7);
    if (ram_range(a, 8)) g3_store_le64(ram+a,v);
}

void g3_ee_generated_step(EEContext* c, unsigned op, unsigned variant);
typedef r128 (*operation)(r128, r128);
static const operation oracle[] = {
    g3_r128_paddb, g3_r128_psubb, g3_r128_paddh, g3_r128_psubh,
    g3_r128_paddw, g3_r128_psubw, g3_r128_pand, g3_r128_por,
    g3_r128_pxor, g3_r128_pnor, g3_r128_pceqb, g3_r128_pceqh,
    g3_r128_pceqw, g3_r128_pextlb, g3_r128_pcpyld,
};
static uint32_t next(uint32_t* state) {
    uint32_t x = *state;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return *state = x;
}
unsigned g3_ee_portable_selftest(void) {
    unsigned fail = 0;
    uint32_t seed = UINT32_C(0x56b5c21a);
    const r128 zero = {{0}};
    static const unsigned dest[] = {3, 1, 2, 0, 3, 3};
    for (unsigned trial = 0; trial < 128; ++trial) {
        r128 a, b;
        for (unsigned i = 0; i < 16; ++i) {
            a.bytes[i] = (uint8_t)next(&seed);
            b.bytes[i] = trial % 4 == 0 ? a.bytes[i] : (uint8_t)next(&seed);
        }
        for (unsigned op = 0; op < sizeof oracle / sizeof oracle[0]; ++op) {
            for (unsigned variant = 0; variant < 6; ++variant) {
                EEContext c = {0};
                memset(ram, 0xa5, sizeof ram);
                g3_r128_store(ram + 16, a);
                g3_r128_store(ram + 32, b);
                uint8_t expected_ram[sizeof ram];
                memcpy(expected_ram, ram, sizeof ram);
                const r128 value = oracle[op](variant == 4 ? zero : a,
                                              variant == 5 ? zero : b);
                const r128 stored = dest[variant] ? value : zero;
                g3_r128_store(expected_ram + 64, stored);
                g3_r128_store(expected_ram + 80, zero);
                bad_address = 0;
                g3_ee_generated_step(&c, op, variant);
                if (bad_address) fail |= 1u;
                if (memcmp(ram, expected_ram, sizeof ram)) fail |= 2u;
                if (memcmp(&c.r[0], &zero, sizeof zero)) fail |= 4u;
                const r128 r1 = dest[variant] == 1 ? value : a;
                const r128 r2 = dest[variant] == 2 ? value : b;
                const r128 r3 = dest[variant] == 3 ? value : zero;
                if (memcmp(&c.r[1], &r1, sizeof r1) ||
                    memcmp(&c.r[2], &r2, sizeof r2) ||
                    memcmp(&c.r[3], &r3, sizeof r3)) fail |= 8u;
                for (unsigned i = 4; i < 32; ++i)
                    if (memcmp(&c.r[i], &zero, sizeof zero)) fail |= 16u;
                const r128 scratch = dest[variant] == 0 ? value : a;
                if (memcmp(&c.scratch, &scratch, sizeof scratch)) fail |= 32u;
            }
        }
    }
    return fail;
}

void g3_ee_scalar_generated(EEContext* c);

/* Independent scalar oracle: use unsigned arithmetic and byte shifts,
 * rather than calling the portable EE getters, setters or RAM helpers. */
static void ref_store(uint8_t* p, uint64_t value, unsigned count) {
    for (unsigned i = 0; i < count; ++i) p[i] = (uint8_t)(value >> (8u*i));
}
static uint64_t ref_sx(uint64_t value, unsigned bits) {
    uint64_t sign = UINT64_C(1) << (bits - 1);
    return (value ^ sign) - sign;
}
static uint64_t ref_sx32(uint64_t value) { return ref_sx(value & UINT32_MAX, 32); }

unsigned g3_ee_scalar_selftest(void) {
    static const uint64_t edges[] = {
        0, 1, UINT64_MAX, UINT64_C(0x8000000000000000), UINT64_C(0x7fffffffffffffff),
        UINT64_C(0x0000000080000000), UINT64_C(0x000000007fffffff),
        UINT64_C(0x00000000ffffffff), UINT64_C(0x0000000000000080),
        UINT64_C(0x0000000000008000), UINT64_C(0x000000000000007f),
        UINT64_C(0x0000000000007fff), UINT64_C(0x01020304a1b2c3d4)
    };
    unsigned fail = 0;
    uint32_t seed = UINT32_C(0x4c0af197);
    for (unsigned trial = 0; trial < 512; ++trial) {
        uint64_t x;
        if (trial < sizeof edges / sizeof edges[0]) x = edges[trial];
        else {
            uint32_t low = next(&seed), high = next(&seed);
            x = ((uint64_t)high << 32) | low;
        }
        EEContext c = {0};
        /* Every nonzero register starts with distinct upper and lower bytes;
         * untouched registers and every high half must survive. */
        for (unsigned reg = 1; reg < 32; ++reg)
            for (unsigned byte = 0; byte < 16; ++byte)
                c.r[reg].bytes[byte] = (uint8_t)(reg * 19u + byte * 7u + trial);
        ref_store(c.r[1].bytes, UINT64_C(0x89abcdef00000020), 8);
        ref_store(c.r[2].bytes, x, 8);
        EEContext expected = c;
        uint8_t expected_ram[sizeof ram];
        memset(ram, 0xa5, sizeof ram);
        memcpy(expected_ram, ram, sizeof ram);
        uint64_t sx32 = ref_sx32(x), ux32 = x & UINT32_MAX;
        uint64_t sx16 = ref_sx(x & UINT16_MAX,16), sx8 = ref_sx(x & UINT8_MAX,8);
        const uint64_t sign = UINT64_C(1) << 63;
        ref_store(expected_ram+32, x, 4);
        ref_store(expected_ram+36, x, 2);
        ref_store(expected_ram+38, x, 1);
        ref_store(expected_ram+40, x, 8);
        ref_store(expected_ram+28, x, 4);
        ref_store(expected_ram+48, 0, 4);
        ref_store(expected_ram+52, sx32+5, 4);
        const uint64_t low_values[] = {
            ref_sx32(sx32+5), ux32, sx16, x & UINT16_MAX, sx8, x & UINT8_MAX,
            x+1, ref_sx32(sx32-1), x-1, x|UINT64_C(0x8101),
            UINT64_C(0xffffffff80010000), ref_sx32(sx32+ux32), x+ux32,
            (sx32 ^ sign) < (ux32 ^ sign), sx32 < ux32, x^ux32,
            ref_sx32(ux32<<3), x>>35, UINT64_MAX, sx32
        };
        for (unsigned i = 0; i < sizeof low_values / sizeof low_values[0]; ++i)
            ref_store(expected.r[i+3].bytes, low_values[i], 8);
        bad_address = 0;
        g3_ee_scalar_generated(&c);
        if (bad_address) fail |= 1u;
        if (memcmp(ram, expected_ram, sizeof ram)) fail |= 2u;
        for (unsigned reg = 0; reg < 32; ++reg) {
            if (memcmp(c.r[reg].bytes, expected.r[reg].bytes, 8)) fail |= 4u;
            if (memcmp(c.r[reg].bytes+8, expected.r[reg].bytes+8, 8)) fail |= 8u;
        }
        if (memcmp(&c.scratch, &expected.scratch, sizeof c.scratch)) fail |= 16u;
    }
    /* The isolated RAM backend must reject invalid addresses without writes. */
    uint8_t snapshot[sizeof ram];
    memcpy(snapshot, ram, sizeof ram);
    bad_address = 0;
    ee_wr32(UINT32_MAX, 0);
    if (ee_rd16(sizeof ram-1) != 0 || bad_address != 2 ||
        memcmp(snapshot, ram, sizeof ram)) fail |= 32u;
    return fail;
}
