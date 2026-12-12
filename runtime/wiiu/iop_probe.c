/* Exercise the actual upstream generated-code IOP interface, not a simulator
 * of its accessors. No game assets or generated game code are necessary. */
#include "iop_recomp.h"
#include <stdint.h>

static uint8_t ram[64];
uint8_t* g_iop_ram = ram;
volatile int g_iop_irq_pending;
static uint32_t last_addr, last_val;
static int last_size;
uint32_t iop_io_rd(uint32_t a, int size) {
    last_addr = a; last_size = size; return UINT32_C(0x12345678);
}
void iop_io_wr(uint32_t a, uint32_t v, int size) {
    last_addr = a; last_val = v; last_size = size;
}
unsigned g3_iop_selftest(void) {
    unsigned fail = 0;
    memset(ram, 0, sizeof ram);
    iop_wr32(4, UINT32_C(0x90abcdef));
    if (ram[4]!=0xef || ram[5]!=0xcd || ram[6]!=0xab || ram[7]!=0x90) fail |= 1;
    if (iop_rd32(4)!=UINT32_C(0x90abcdef) || iop_rd16(6)!=0x90ab || iop_rd8(5)!=0xcd) fail |= 2;
    iop_wr16(6, 0x1234);
    if (iop_rd32(4)!=UINT32_C(0x1234cdef)) fail |= 4;
    if (iop_rd32(0x80000004)!=UINT32_C(0x1234cdef)) fail |= 8;
    IOPContext c = {0};
    /* Little-endian unaligned load/store pair (address 5). */
    iop_wr32(8, UINT32_C(0x88776655));
    iop_lwl(&c, 1, 8); iop_lwr(&c, 1, 5);
    if (c.r[1]!=UINT32_C(0x551234cd)) fail |= 16;
    c.r[1] = UINT32_C(0xa1b2c3d4);
    iop_swl(&c, 1, 8); iop_swr(&c, 1, 5);
    if (iop_rd32(4)!=UINT32_C(0xb2c3d4ef) || iop_rd32(8)!=UINT32_C(0x887766a1)) fail |= 32;
    if (iop_rd16(0x1f801000)!=0x5678 || last_addr!=0x1f801000 || last_size!=2) fail |= 64;
    iop_wr32(0x1f801004, 0xabcdef01);
    if (last_addr!=0x1f801004 || last_size!=4 || last_val!=0xabcdef01) fail |= 128;
    return fail;
}
