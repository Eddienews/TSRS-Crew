"""Host tests use fabricated networks only."""
import json
import subprocess
import tempfile
from pathlib import Path
from wifi_config import generate

root = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as tmp:
    source = Path(tmp) / "list.json"
    header = Path(tmp) / "KnownWifi.hpp"
    exe = Path(tmp) / "test"
    first = dict(ssid="First", password='demo"pass\\word')
    second = dict(ssid="Second", password="example-key")
    for data in [None, [], [first], [first, second]]:
        if data is not None:
            source.write_text(json.dumps(data))
        generate(source, header)
        subprocess.run(["g++", "-std=c++11", "-I", tmp, "-I", root/"wifi-test",
                        "-I", root.parent/"include", "-I", root.parent/"src", root/"wifi-test/check.cpp", "-o", exe], check=True)
        subprocess.run([exe], check=True)
    for data in ['[', '{}', json.dumps([first,first]), '[{"ssid":"bad"}]',
                 json.dumps([dict(ssid="x"*33,password="example-key")]),
                 json.dumps([dict(ssid="First",password="short")])]:
        source.write_text(data)
        try:
            generate(source, header)
        except ValueError as error:
            assert "First" not in str(error) and "short" not in str(error)
        else:
            raise AssertionError("Invalid JSON configuration was accepted")
print("Wi-Fi configuration, priority, timeout, failover, retry and offline checks passed.")
