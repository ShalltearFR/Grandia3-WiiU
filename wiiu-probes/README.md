# Grandia III Wii U technical probes

This is a standalone host test suite for portable R5900 helpers and a mocked graphics interface. No disc image or console is required. This repository does not build the game or ship a playable binary.

Run `bash tester.sh` from a clean checkout on Linux with Python 3, GCC, Bash and the standard C library development headers. The script regenerates nine synthetic fixtures in the checkout, checks the generators, then runs CPU and mock GX2 tests. Passing these tests does not establish hardware performance or compatibility.

See NOTICE.md and LICENSE for the upstream attribution.
