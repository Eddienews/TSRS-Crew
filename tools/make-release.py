#!/usr/bin/env python3
"""Collect one release into a folder: the installer page, the four images it
writes over USB, and the signed manifest that both the page and clocks
looking for an update read."""
import argparse
import json
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / ".pio" / "build" / "crew_auto"
BOOT_APP0 = ROOT / ".pio-core/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin"


def version():
    text = (ROOT / "platformio.ini").read_text(encoding="utf-8")
    found = re.search(r'^version = -DCREW_VERSION=\\"v([0-9]+(?:\.[0-9]+)*)[^"\\]*\\"', text, re.M)
    if not found:
        sys.exit("No CREW_VERSION in platformio.ini.")
    return found.group(1)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", help="where to put the release, a new or empty folder")
    parser.add_argument("--firmware", default=str(BUILD / "firmware.bin"),
                        help="the application image, if not the one just built")
    parser.add_argument("--key", help="private key, if not private/update-key.pem")
    args = parser.parse_args()
    out = Path(args.folder)
    if out.exists() and any(out.iterdir()):
        sys.exit(f"{out} is not empty.")
    out.mkdir(parents=True, exist_ok=True)
    number = version()
    prefix = number.replace(".", "")  # Images are cached on the way: a new name each release.
    parts = []
    for name, source, offset in (("bootloader", BUILD / "bootloader.bin", 0x1000),
                                 ("partitions", BUILD / "partitions.bin", 0x8000),
                                 ("boot_app0", BOOT_APP0, 0xe000),
                                 ("firmware", Path(args.firmware), 0x10000)):
        if not source.exists():
            sys.exit(f"{source} is missing. Build crew_auto first.")
        target = f"{prefix}-{name}.bin"
        shutil.copyfile(source, out / target)
        parts.append({"path": target, "offset": offset})
    if f"v{number}".encode() not in (out / parts[-1]["path"]).read_bytes():
        sys.exit(f"The application image is not version {number}. Build crew_auto again.")
    manifest = {"name": "TSRS Crew", "version": number,
                # The installer offers to erase, and does not wait for a Wi-Fi dialogue the clock lacks.
                "new_install_prompt_erase": True, "new_install_improv_wait_time": 0,
                "builds": [{"chipFamily": "ESP32", "parts": parts}]}
    (out / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    sign = [sys.executable, str(ROOT / "tools" / "sign-update.py"), "sign", str(out / "manifest.json")]
    subprocess.run(sign + (["--key", args.key] if args.key else []), check=True)
    shutil.copyfile(ROOT / "installer" / "index.html", out / "index.html")
    shutil.copyfile(ROOT / "NOTICES.txt", out / "NOTICES.txt")
    print(f"Release {number} is in {out}. Upload the images first and manifest.json last.")


if __name__ == "__main__":
    main()
