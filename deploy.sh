#!/usr/bin/env bash
# Deploy only to the previously identified Segment Crew CYD.
set -euo pipefail
umask 077
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
export PLATFORMIO_CORE_DIR="$PWD/.pio-core"
export PATH="$PWD/.venv/bin:$PATH"

fail() { printf 'Deployment stopped: %s\n' "$*" >&2; exit 1; }
case "${1:-}" in
    "") mode=upload ;;
    --check) mode=check ;;
    --build-only) mode=build ;;
    -h|--help) echo 'Usage: ./deploy.sh [--check | --build-only]'; exit 0 ;;
    *) fail 'Use ./deploy.sh --help' ;;
esac
(( $# <= 1 )) || fail 'Expected at most one option.'
(( EUID != 0 )) || fail 'Run ./deploy.sh as your normal user, without sudo.'
python="$PWD/.venv/bin/python"
pio="$PWD/.venv/bin/pio"
esp="$PLATFORMIO_CORE_DIR/packages/tool-esptoolpy/esptool.py"
[[ -x $python && -x $pio ]] || fail 'Set up .venv first. See README.md under Linux build.'

case "$(uname -s)" in
    Darwin) port_pattern='^/dev/cu\.(wch)?usbserial[-[:alnum:]]*$' ;;
    *) port_pattern='^/dev/ttyUSB[0-9]+$' ;;
esac

# Python instead of stat(1), whose options differ between Linux and macOS.
device_id() {
    "$python" -c 'import os, sys; s = os.stat(sys.argv[1]); print(f"{s.st_dev}:{s.st_ino}")' "$1"
}

find_port() {
    "$python" - <<'PY'
from serial.tools.list_ports import comports
ports = [p.device for p in comports() if (p.vid, p.pid) == (0x1a86, 0x7523)]
if not ports:
    raise SystemExit("No matching CYD USB adapter. Connect the board with a USB data cable and retry.")
if len(ports) != 1:
    raise SystemExit("Multiple matching USB adapters. Leave only the CYD connected and retry.")
print(ports[0])
PY
}

if [[ $mode != build ]]; then
    port=$(find_port)
    [[ $port =~ $port_pattern && -c $port ]] || fail 'Unexpected or missing USB serial port.'
    [[ -r private/cyd.mac ]] || fail 'Missing private/cyd.mac. See README.md for board identification.'
    # A read loop instead of mapfile: macOS ships bash 3.2.
    paired=()
    while IFS= read -r expected || [[ -n $expected ]]; do
        paired+=("$expected")
    done < private/cyd.mac
    (( ${#paired[@]} )) || fail 'Invalid private/cyd.mac.'
    for expected in "${paired[@]}"; do
        [[ $expected =~ ^([[:xdigit:]]{2}:){5}[[:xdigit:]]{2}$ ]] || fail 'Invalid private/cyd.mac.'
    done
    device=$(device_id "$port")
    echo "Found CYD USB adapter candidate on $port."
fi

if [[ $mode != check ]]; then
    echo 'Building the current default firmware...'
    "$pio" run
    if [[ $mode == build ]]; then exit 0; fi
fi

[[ -f $esp ]] || fail 'Run ./deploy.sh --build-only first to install esptool.'
check_port() {
    [[ $(find_port) == "$port" && $(device_id "$port") == "$device" ]] ||
        fail 'USB device changed. Reconnect the CYD and retry.'
}
check_port
if [[ ! -r $port || ! -w $port ]]; then
    command -v setfacl >/dev/null || fail 'Install the Debian acl package to enable temporary serial access.'
    echo "Requesting temporary serial access to $port until unplugged."
    sudo setfacl -m "u:$(id -u):rw" -- "$port" || fail 'Could not grant serial access.'
    [[ -r $port && -w $port ]] || fail 'Serial access still unavailable.'
fi

echo 'Checking the ESP32 identity...'
if ! identity=$("$python" "$esp" --chip esp32 --port "$port" read_mac 2>&1); then
    printf '%s\n' "$identity" >&2
    fail 'Could not identify the ESP32. Close serial monitors and retry.'
fi
matched=false
for expected in "${paired[@]}"; do
    if grep -Fixq "MAC: $expected" <<<"$identity"; then matched=true; break; fi
done
[[ $matched == true ]] || fail 'Unrecognized CYD. Nothing uploaded.' 
check_port
echo "Verified the paired CYD on $port."
if [[ $mode == check ]]; then exit 0; fi
echo 'Uploading the new firmware. Leave the board connected...'
"$pio" run -t upload --upload-port "$port"
echo 'Deployment complete. The CYD is restarting.'
