"""Generate a private firmware header without exposing credentials in compiler flags."""
import base64
import binascii
import hashlib
import json
import os
import re
from pathlib import Path
from tempfile import NamedTemporaryFile


def load_networks(path):
    if not path.exists():
        return []
    try:
        items = json.loads(path.read_text(encoding="utf-8-sig"))
    except json.JSONDecodeError as exc:
        raise ValueError(f"Invalid JSON at line {exc.lineno}, column {exc.colno}") from None
    except UnicodeError:
        raise ValueError("Expected a UTF-8 file") from None
    if not isinstance(items, list):
        raise ValueError("Expected a JSON array of network objects")
    seen = set()
    for number, item in enumerate(items, 1):
        if not isinstance(item, dict) or set(item) != {"ssid", "password"}:
            raise ValueError(f"Entry {number} needs exactly ssid and password")
        for field, value in item.items():
            if not isinstance(value, str) or "\0" in value:
                raise ValueError(f"Entry {number} needs a valid {field} string")
        try:
            name = item["ssid"].encode()
            key = item["password"].encode()
        except UnicodeError:
            raise ValueError(f"Invalid Unicode in entry {number}") from None
        if not 1 <= len(name) <= 32:
            raise ValueError(f"Entry {number} needs a 1–32 byte SSID")
        if name in seen:
            raise ValueError(f"Duplicate SSID in entry {number}")
        seen.add(name)
        if key and not (8 <= len(key) <= 63 or
                        len(key) == 64 and all(c in b'0123456789abcdefABCDEF' for c in key)):
            raise ValueError(f"Entry {number} needs an 8–63 byte password, 64 hex digits or an empty string")
    return items


# The supported POSIX subset uses explicit DST rules, avoiding libc defaults.
_name = r"[A-Za-z]{3,10}"
_hms = r"(?:[01]?[0-9]|2[0-3])(?::[0-5][0-9](?::[0-5][0-9])?)?"
_offset = rf"[+-]?{_hms}"
_rule = rf"M(?:[1-9]|1[0-2])\.[1-5]\.[0-6](?:/{_hms})?"
_posix = re.compile(rf"{_name}{_offset}(?:{_name}(?:{_offset})?,{_rule},{_rule})?")


def load_clock(path):
    if not path.exists():
        return {}
    try:
        data = json.loads(path.read_text(encoding="utf-8-sig"))
    except json.JSONDecodeError as exc:
        raise ValueError(f"Invalid JSON at line {exc.lineno}, column {exc.colno}") from None
    except UnicodeError:
        raise ValueError("Expected a UTF-8 file") from None
    if not isinstance(data, dict) or not set(data) <= {"timezone", "ntp", "dateformat"}:
        raise ValueError('Expected a JSON object with optional "timezone", "ntp" and "dateformat"')
    if "dateformat" in data and data["dateformat"] not in ("dmy", "mdy", "iso"):
        raise ValueError('Expected dateformat to be "dmy", "mdy" or "iso"')
    for field, value in data.items():
        if field == "dateformat":
            continue
        if not isinstance(value, str) or "\0" in value:
            raise ValueError(f"Expected a valid {field} string")
        raw = value.encode()
        if not 1 <= len(raw) <= 253 or not all(32 <= b < 127 for b in raw):
            raise ValueError(f"Expected a 1–253 byte printable ASCII {field}")
        if field == "timezone" and (len(raw) > 80 or not _posix.fullmatch(value)):
            raise ValueError("Expected a POSIX timezone like UTC0 or EST5EDT,M3.2.0,M11.1.0 (80 bytes maximum)")
        if field == "ntp" and not all(c in b"0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ.-" for c in raw):
            raise ValueError("Expected an NTP hostname or IP address")
    return data


def literal(text):
    # Fixed-width escapes preserve quotes, backslashes and UTF-8 bytes.
    return '"' + ''.join('\\%03o' % byte for byte in text.encode()) + '"'


def write_if_changed(target, content):
    target.parent.mkdir(parents=True, exist_ok=True)
    if not target.exists() or target.read_bytes() != content:
        with NamedTemporaryFile(dir=target.parent, delete=False) as temp:
            temp.write(content)
        os.replace(temp.name, target)


def generate(source, target):
    entries = load_networks(source)
    rows = ["#pragma once", "namespace known {",
            "struct Network { const char *ssid; const char *password; };",
            "constexpr Network entries[] = {"]
    for item in entries:
        rows.append("    {%s, %s}," % (literal(item["ssid"]), literal(item["password"])))
    rows += ["    {nullptr, nullptr}", "};",
             "constexpr unsigned count = sizeof(entries)/sizeof(entries[0])-1;", "}"]
    write_if_changed(target, ("\n".join(rows) + "\n").encode())


def generate_clock(source, target):
    data = load_clock(source)
    rows = ["#pragma once", "namespace clockcfg {"]
    for field in ("timezone", "ntp"):
        value = literal(data[field]) if field in data else "nullptr"
        rows.append(f"constexpr const char *{field} = {value};")
    # 0 = dd/mm/yyyy, 1 = mm/dd/yyyy, 2 = yyyy-mm-dd (ISO).
    fmt = {"dmy": 0, "mdy": 1, "iso": 2}[data.get("dateformat", "dmy")]
    rows.append(f"constexpr unsigned dateformat = {fmt};")
    rows.append("}")
    write_if_changed(target, ("\n".join(rows) + "\n").encode())


# Where a build's clocks look for updates, and how they name themselves to
# the weather service. Both belong to whoever makes the build, so they live
# in a local file and not in the repository.
_contact = re.compile(r"[A-Za-z0-9@._:/+-]{4,60}")
_https = re.compile(r"https://[A-Za-z0-9.-]+(?::[0-9]{1,5})?/[A-Za-z0-9._~/%+-]*")


def load_product(path):
    if not path.exists():
        return {}
    try:
        data = json.loads(path.read_text(encoding="utf-8-sig"))
    except json.JSONDecodeError as exc:
        raise ValueError(f"Invalid JSON at line {exc.lineno}, column {exc.colno}") from None
    except UnicodeError:
        raise ValueError("Expected a UTF-8 file") from None
    if not isinstance(data, dict) or not set(data) <= {"update_url", "weather_contact"}:
        raise ValueError('Expected a JSON object with optional "update_url" and "weather_contact"')
    for field, value in data.items():
        if not isinstance(value, str):
            raise ValueError(f"Expected a {field} string")
    if "update_url" in data and (len(data["update_url"]) > 200 or not _https.fullmatch(data["update_url"])):
        raise ValueError("Expected update_url to be an https:// address of a manifest (200 bytes maximum)")
    if "weather_contact" in data and not _contact.fullmatch(data["weather_contact"]):
        raise ValueError("Expected weather_contact to be a site or an e-mail address, 4 to 60 characters")
    return data


def generate_product(source, target):
    data = load_product(source)
    rows = ["#pragma once", "namespace productcfg {"]
    for field, name in (("update_url", "updateUrl"), ("weather_contact", "weatherContact")):
        value = literal(data[field]) if field in data else "nullptr"
        rows.append(f"constexpr const char *{name} = {value};")
    rows.append("}")
    write_if_changed(target, ("\n".join(rows) + "\n").encode())
    return data


# SubjectPublicKeyInfo for an uncompressed P-256 point: fixed header, 65-byte key.
_p256 = bytes.fromhex("3059301306072a8648ce3d020106082a8648ce3d03010703420004")


def load_update_key(path):
    """Return the DER public key that update signatures are checked against, or b""."""
    if not path.exists():
        return b""
    lines = path.read_text(encoding="ascii", errors="replace").split()
    body = "".join(line for line in lines if "-----" not in line and line not in ("PUBLIC", "KEY"))
    if "PRIVATE" in lines:
        raise ValueError("Expected a public key. Never build a private key into firmware")
    try:
        der = base64.b64decode(body, validate=True)
    except (binascii.Error, ValueError):
        raise ValueError("Expected a PEM public key") from None
    if len(der) != len(_p256) + 64 or not der.startswith(_p256):
        raise ValueError("Expected a P-256 public key")
    return der


def generate_update_key(source, target):
    der = load_update_key(source)
    rows = ["#pragma once", "namespace updatekey {",
            "// Empty means updates are accepted on their checksum alone.",
            "constexpr unsigned char der[] = {%s};" % (", ".join(str(b) for b in der) or "0"),
            "constexpr unsigned size = %d;" % len(der), "}"]
    write_if_changed(target, ("\n".join(rows) + "\n").encode())
    return hashlib.sha256(der).hexdigest()[:16] if der else None


if "Import" in globals():
    Import("env")
    root = Path(env.subst("$PROJECT_DIR"))
    out = root / ".pio" / "generated" / env.subst("$PIOENV")
    try:
        generate(root / "wifi.local.json", out / "KnownWifi.hpp")
    except ValueError as exc:
        print(f"wifi.local.json: {exc}")
        env.Exit(1)
    try:
        generate_clock(root / "clock.local.json", out / "ClockConfig.hpp")
    except ValueError as exc:
        print(f"clock.local.json: {exc}")
        env.Exit(1)
    try:
        key = root / env.GetProjectOption("custom_update_key", "update-key.pub.pem")
        mark = generate_update_key(key, out / "UpdateKey.hpp")
    except ValueError as exc:
        print(f"update key: {exc}")
        env.Exit(1)
    try:
        product = generate_product(root / "product.local.json", out / "ProductConfig.hpp")
    except ValueError as exc:
        print(f"product.local.json: {exc}")
        env.Exit(1)
    print("Updates from: " + product.get("update_url", "nowhere (product.local.json has no update_url)"))
    print("Weather contact: " + product.get("weather_contact", "none, so no weather (product.local.json has no weather_contact)"))
    print(f"Updates: signature required, key {mark}" if mark else
          "Updates: NOT SIGNED (no update key found)")
    env.Append(CPPPATH=[str(out)])
