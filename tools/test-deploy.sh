#!/usr/bin/env bash
# Exercise deployment control flow without serial hardware, real sudo or writes to a board.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
export trace="$tmp/trace" fake="$tmp/ttyUSB7"
mkdir -p "$tmp"/{.venv/bin,.pio-core/packages/tool-esptoolpy,private,serial/tools}
touch "$tmp"/{.pio-core/packages/tool-esptoolpy/esptool.py,serial/__init__.py,serial/tools/__init__.py}
echo '01:23:45:67:89:ab' > "$tmp/private/cyd.mac"
# Map the device-node checks to a private regular file in the test fixture.
sed 's@\^/dev/ttyUSB@^$tmp/ttyUSB@;s/-c \$port/-f $port/' deploy.sh > "$tmp/deploy.sh"
export tmp PYTHONPATH="$tmp"
ln -s "$(command -v python3)" "$tmp/.venv/bin/python"
cat > "$tmp/serial/tools/list_ports.py" <<'PY'
import os
from types import SimpleNamespace
def comports():
    candidate=SimpleNamespace(device=os.environ['fake'],vid=0x1a86,pid=0x7523)
    return [SimpleNamespace(device='unrelated',vid=1,pid=2)]+[candidate]*int(os.getenv('ports','1'))
PY
cat > "$tmp/.pio-core/packages/tool-esptoolpy/esptool.py" <<'PY'
import os, sys
assert sys.argv[1:]==['--chip','esp32','--port',os.environ['fake'],'read_mac']
print('MAC:',os.getenv('mac','01:23:45:67:89:ab'))
if os.getenv('swap'):
    os.rename(os.environ['fake'],os.environ['fake']+'.old')
    open(os.environ['fake'],'w').close()
PY
cat > "$tmp/.venv/bin/pio" <<'SH'
#!/bin/bash
echo "$*" >> "$trace"
exit "${build_status:-0}"
SH
cat > "$tmp/.venv/bin/sudo" <<'SH'
#!/bin/bash
[[ "$*" == "setfacl -m u:$(id -u):rw -- $fake" ]] || exit 1
echo permission >> "$trace"
chmod 600 "$fake"
SH
chmod +x "$tmp/.venv/bin/"{pio,sudo} "$tmp/deploy.sh"
touch "$fake"
chmod 400 "$fake"
deploy="$tmp/deploy.sh"
expect_stop() {
    : > "$trace"
    if "$@" >"$tmp/output" 2>&1; then echo "Unexpected success: $*"; exit 1; fi
    if grep -q upload "$trace"; then echo 'Unexpected upload'; exit 1; fi
}
expect_stop env ports=0 "$deploy"
expect_stop env ports=2 "$deploy"
expect_stop env build_status=1 "$deploy"
"$deploy" --check
[[ $(cat "$trace") == $'run\npermission' ]]
expect_stop env mac=00:00:00:00:00:00 "$deploy"
expect_stop env swap=1 "$deploy"
echo '12:34:56:78:9a:bc' >> "$tmp/private/cyd.mac"
env mac=12:34:56:78:9a:bc "$deploy" --check
expect_stop env mac=00:00:00:00:00:00 "$deploy"
: > "$trace"
"$deploy"
[[ $(cat "$trace") == "$(printf 'run\nrun -t upload --upload-port %s' "$fake")" ]]
echo 'Simulated deployment tests passed.'
