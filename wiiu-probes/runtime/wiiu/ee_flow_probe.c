/* Independent oracle for synthetic full-function control flow. */
#include "g3_ee_portable.h"
#include <string.h>

void g3_flow_00001000(EEContext* c);
void g3_flow_00002000(EEContext* c);
void g3_flow_00004000(EEContext* c);

static void write_low(r128* r, uint64_t value) {
    for (unsigned i = 0; i < 8; ++i) r->bytes[i] = (uint8_t)(value >> (i*8));
}
static void init(EEContext* c) {
    memset(c, 0, sizeof *c);
    for (unsigned reg = 1; reg < 32; ++reg)
        for (unsigned byte = 8; byte < 16; ++byte)
            c->r[reg].bytes[byte] = (uint8_t)(reg*13 + byte*7);
    memset(&c->scratch, 0xa5, sizeof c->scratch);
}
static int same_regs(const EEContext* c, const EEContext* e) {
    return !memcmp(c->r, e->r, sizeof c->r) && !memcmp(&c->scratch, &e->scratch, sizeof c->scratch);
}

unsigned g3_ee_flow_selftest(void) {
    static const uint64_t pairs[][2] = {
        {0,0}, {0,1}, {1,0}, {UINT64_MAX,0}, {UINT64_MAX,UINT64_MAX},
        {UINT64_C(0x000000007fffffff), UINT64_C(0xffffffff80000000)},
        {UINT64_C(0x100000000),0}, {0,UINT64_C(0x100000000)},
        {UINT64_C(0x8000000000000000),UINT64_C(0x8000000000000000)}
    };
    static const uint64_t signs[] = {0, 1, UINT64_MAX, UINT64_C(0x8000000000000000), UINT64_C(0x7fffffffffffffff), UINT64_C(0x100000000)};
    unsigned fail = 0;
    for (unsigned i = 0; i < sizeof pairs / sizeof pairs[0]; ++i) {
        for (unsigned j = 0; j < sizeof signs / sizeof signs[0]; ++j) {
            EEContext c, e;
            init(&c);
            uint64_t a = pairs[i][0], b = pairs[i][1], v = signs[j];
            write_low(&c.r[1], a); write_low(&c.r[2], b); write_low(&c.r[5], v);
            e = c;
            uint64_t after = ((a+1)&UINT32_MAX);
            if (after & UINT64_C(0x80000000)) after |= UINT64_C(0xffffffff00000000);
            int positive = v != 0 && !(v >> 63);
            write_low(&e.r[1], after);
            write_low(&e.r[3], a == b ? 0 : 10);
            write_low(&e.r[4], after != b ? 1 : 10);
            write_low(&e.r[6], positive ? 11 : 1);
            write_low(&e.r[7], positive ? 1 : 10);
            write_low(&e.r[8], 0); write_low(&e.r[9], 3);
            write_low(&e.r[10], 1); write_low(&e.r[11], 1);
            g3_flow_00001000(&c);
            if (!same_regs(&c, &e)) fail |= 1u;
            if (c.flow_loops != 2 || c.flow_limit_hit) fail |= 2u;
        }
        EEContext c, e;
        init(&c);
        write_low(&c.r[1], pairs[i][0]); write_low(&c.r[2], pairs[i][1]);
        e = c;
        write_low(&e.r[16], 1); write_low(&e.r[17], 1);
        write_low(&e.r[18], pairs[i][0] == pairs[i][1] ? 1 : 0);
        write_low(&e.r[19], 1);
        g3_flow_00004000(&c);
        if (!same_regs(&c, &e) || c.flow_loops || c.flow_limit_hit) fail |= 4u;
    }
    EEContext c, e;
    init(&c);
    const uint64_t original_ra = UINT64_C(0x1234567887654321);
    write_low(&c.r[31], original_ra);
    e = c;
    write_low(&e.r[12], 0x200c); write_low(&e.r[13], 0x200c);
    write_low(&e.r[14], 111); write_low(&e.r[15], original_ra);
    g3_flow_00002000(&c);
    if (!same_regs(&c, &e) || c.flow_loops || c.flow_limit_hit) fail |= 8u;
    return fail;
}
