/* Wii U platform bring-up only. This does not start Grandia III yet. */
#include <coreinit/time.h>
#include <coreinit/thread.h>
#include <whb/proc.h>
#include <whb/log.h>
#include <whb/log_console.h>
#include "probe_checks.h"

unsigned g3_iop_selftest(void);
int main(void) {
    WHBProcInit();
    WHBLogConsoleInit();
    WHBLogPrintf("Grandia III: Wii U / v0.0.1-alpha");
    WHBLogPrintf("Diagnostic only - game runtime not linked");
    uint32_t order = UINT32_C(0x01020304);
    const int big = *(const uint8_t*)&order == 1;
    unsigned endian = g3_endian_selftest();
    unsigned iop = g3_iop_selftest();
    WHBLogPrintf("Host: %s-endian, %u-bit pointers", big ? "big" : "little", (unsigned)(sizeof(void*)*8));
    WHBLogPrintf("Endian helpers: %s (0x%x)", endian ? "FAIL" : "PASS", endian);
    WHBLogPrintf("IOP memory: %s (0x%x)", iop ? "FAIL" : "PASS", iop);
    WHBLogPrintf("Expected: big-endian, 32-bit, PASS, PASS");
    WHBLogPrintf("Press HOME to exit. Photograph this screen.");
    while (WHBProcIsRunning()) {
        WHBLogConsoleDraw();
        OSSleepTicks(OSMillisecondsToTicks(100));
    }
    WHBLogConsoleFree();
    WHBProcShutdown();
    return endian || iop || !big || sizeof(void*) != 4;
}
