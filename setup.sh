#!/usr/bin/env bash
# Create a NEW local clone only. Does not publish or modify existing repos.
set -euo pipefail
base=a11695f60f18bcb746fcca4273be596429847b23
here=$(cd -- "$(dirname -- "$0")" && pwd)
dest=${1:-Grandia3-OpenSkies-WiiU}
if [[ -e "$dest" || -L "$dest" ]]; then
    echo "Destination already exists: $dest (refusing to overwrite)" >&2
    exit 1
fi
git clone --no-checkout https://github.com/GranasSabre/Grandia3-OpenSkies.git "$dest"
cd "$dest"
git checkout -B main "$base"
git remote rename origin upstream
cp -a "$here/overlay/." .
python3 tools/apply_wiiu_scalar_port.py
bash tools/test_wiiu_host.sh
git diff --check
printf '\nLocal port ready. Review git status / git diff before committing.\n'
