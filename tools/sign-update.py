#!/usr/bin/env python3
"""Create the update signing key, or add a checksum and signature to a manifest.

  tools/sign-update.py keygen
  tools/sign-update.py sign release/manifest.json
  tools/sign-update.py message VERSION SHA256

The private key stays in private/, which git ignores. Keep a copy somewhere
safe: without it no clock built with the matching public key can be updated,
and anyone who has it can update them. Needs the openssl command.
"""
import argparse
import hashlib
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
APP_OFFSET = 0x10000


def message(version, sha256):
    """The exact bytes the clock signs off on: one version tied to one image."""
    return f"crew-update-v1\n{version}\n{sha256.lower()}\n".encode()


def openssl(*args, data=None):
    try:
        done = subprocess.run(["openssl", *args], input=data, capture_output=True)
    except FileNotFoundError:
        sys.exit("The openssl command is needed and was not found.")
    if done.returncode:
        sys.exit("openssl failed: " + done.stderr.decode(errors="replace").strip())
    return done.stdout


def public_pem(key):
    return openssl("pkey", "-in", str(key), "-pubout")


def sign(key, version, sha256):
    text = message(version, sha256)
    signature = openssl("dgst", "-sha256", "-sign", str(key), data=text)
    with tempfile.TemporaryDirectory() as tmp:
        pub, sig = Path(tmp) / "pub.pem", Path(tmp) / "sig"
        pub.write_bytes(public_pem(key))
        sig.write_bytes(signature)
        openssl("dgst", "-sha256", "-verify", str(pub), "-signature", str(sig), data=text)
    return signature.hex()


def keygen(args):
    key, public = Path(args.key), Path(args.public)
    if key.exists():
        sys.exit(f"{key} already exists. Clocks trust the key they were built with, "
                 "so it is never replaced automatically.")
    key.parent.mkdir(parents=True, exist_ok=True)
    old = os.umask(0o077)
    try:
        key.write_bytes(openssl("genpkey", "-algorithm", "EC", "-pkeyopt",
                                "ec_paramgen_curve:P-256"))
    finally:
        os.umask(old)
    public.write_bytes(public_pem(key))
    print(f"Private key: {key}  (keep it secret and keep a backup)")
    print(f"Public key:  {public}  (built into the firmware)")


def sign_manifest(args):
    path = Path(args.manifest)
    manifest = json.loads(path.read_text(encoding="utf-8"))
    version = manifest.get("version")
    if not isinstance(version, str) or not version or "\n" in version:
        sys.exit("The manifest needs a one-line version string.")
    parts = [part for build in manifest.get("builds", []) if build.get("chipFamily") == "ESP32"
             for part in build.get("parts", []) if part.get("offset") == APP_OFFSET]
    if len(parts) != 1:
        sys.exit("Expected exactly one ESP32 part at offset 65536.")
    part = parts[0]
    if "://" in part["path"]:
        sys.exit("The application path must be a file beside the manifest to be hashed.")
    image = path.parent / part["path"]
    part["sha256"] = hashlib.sha256(image.read_bytes()).hexdigest()
    part["signature"] = sign(args.key, version, part["sha256"])
    path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(f"Signed {image.name} as version {version}")
    print(f"sha256    {part['sha256']}")
    print(f"signature {part['signature']}")


def sign_message(args):
    if len(args.sha256) != 64 or any(c not in "0123456789abcdefABCDEF" for c in args.sha256):
        sys.exit("SHA256 must be 64 hex digits.")
    print(sign(args.key, args.version, args.sha256))


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    sub = parser.add_subparsers(dest="command", required=True)
    default_key = str(ROOT / "private" / "update-key.pem")
    a = sub.add_parser("keygen", help="create a new key pair")
    a.add_argument("--key", default=default_key)
    a.add_argument("--public", default=str(ROOT / "update-key.pub.pem"))
    a.set_defaults(run=keygen)
    b = sub.add_parser("sign", help="add sha256 and signature to a manifest")
    b.add_argument("manifest")
    b.add_argument("--key", default=default_key)
    b.set_defaults(run=sign_manifest)
    c = sub.add_parser("message", help="sign a version and checksum directly")
    c.add_argument("version")
    c.add_argument("sha256")
    c.add_argument("--key", default=default_key)
    c.set_defaults(run=sign_message)
    args = parser.parse_args()
    args.run(args)


if __name__ == "__main__":
    main()
