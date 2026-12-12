Grandia3-OpenSkies-WiiU – v0.0.1-alpha source starter

This archive contains original port changes and a setup script, not the full
upstream repository, not a compiled WUHB, and no commercial game data.

Run from a directory where you want the new clone:
    bash /path/to/wiiu-port-v001/setup.sh Grandia3-OpenSkies-WiiU
    cd Grandia3-OpenSkies-WiiU
    git status
    git diff
    git add runtime/include/g3_endian.h runtime/include/ee_recomp.h runtime/include/iop_recomp.h runtime/src/memory.h runtime/src/main.cpp runtime/wiiu tools/apply_wiiu_scalar_port.py tools/test_wiiu_host.sh tools/build_wiiu.sh docs/WIIU_PORT.md
    git commit -m "Begin Wii U port: endian-safe scalar access and diagnostic"

If you have authenticated GitHub CLI and want a NEW private repository:
    gh repo create ShalltearFR/Grandia3-OpenSkies-WiiU --private --source=. --remote=origin --push

Choose --public instead of --private if you intend public distribution.
The setup script never publishes anything and refuses an existing destination.
The original project remains available as the upstream Git remote.

See docs/WIIU_PORT.md in the resulting repository for the build instructions.
