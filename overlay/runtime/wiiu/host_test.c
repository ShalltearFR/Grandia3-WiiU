#include <stdio.h>
#include "probe_checks.h"
unsigned g3_iop_selftest(void);
int main(void) {
    unsigned endian = g3_endian_selftest(), iop = g3_iop_selftest();
    printf("Endian helpers: %s (0x%x)\n", endian ? "FAIL" : "PASS", endian);
    printf("IOP interface: %s (0x%x)\n", iop ? "FAIL" : "PASS", iop);
    return endian || iop;
}
