"""Generate a private firmware header without exposing credentials in compiler flags."""
import json
import os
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


def literal(text):
    # Fixed-width escapes preserve quotes, backslashes and UTF-8 bytes.
    return '"' + ''.join('\\%03o' % byte for byte in text.encode()) + '"'


def generate(source, target):
    entries = load_networks(source)
    rows = ["#pragma once", "namespace known {",
            "struct Network { const char *ssid; const char *password; };",
            "constexpr Network entries[] = {"]
    for item in entries:
        rows.append("    {%s, %s}," % (literal(item["ssid"]), literal(item["password"])))
    rows += ["    {nullptr, nullptr}", "};",
             "constexpr unsigned count = sizeof(entries)/sizeof(entries[0])-1;", "}"]
    content = ("\n".join(rows) + "\n").encode()
    target.parent.mkdir(parents=True, exist_ok=True)
    if not target.exists() or target.read_bytes() != content:
        with NamedTemporaryFile(dir=target.parent, delete=False) as temp:
            temp.write(content)
        os.replace(temp.name, target)


if "Import" in globals():
    Import("env")
    root = Path(env.subst("$PROJECT_DIR"))
    out = root / ".pio" / "generated" / env.subst("$PIOENV")
    try:
        generate(root / "wifi.local.json", out / "KnownWifi.hpp")
    except ValueError as exc:
        print(f"wifi.local.json: {exc}")
        env.Exit(1)
    env.Append(CPPPATH=[str(out)])
