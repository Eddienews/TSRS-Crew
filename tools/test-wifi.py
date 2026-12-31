"""Host tests use fabricated networks only."""
import json
import subprocess
import tempfile
from pathlib import Path
from wifi_config import generate, generate_clock, generate_product, literal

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

with tempfile.TemporaryDirectory() as tmp:
    clock = Path(tmp) / "clock.json"
    clock_header = Path(tmp) / "ClockConfig.hpp"
    check = Path(tmp) / "clock-check.cpp"
    exe = Path(tmp) / "test"
    check.write_text('''#include "ClockConfig.hpp"
#include <cstring>
int main() {
#ifdef EXPECTED_TZ
    if (!clockcfg::timezone || std::strcmp(clockcfg::timezone, EXPECTED_TZ)) return 1;
#else
    if (clockcfg::timezone) return 1;
#endif
#ifdef EXPECTED_NTP
    if (!clockcfg::ntp || std::strcmp(clockcfg::ntp, EXPECTED_NTP)) return 1;
#else
    if (clockcfg::ntp) return 1;
#endif
#ifdef EXPECTED_FMT
    if (clockcfg::dateformat != EXPECTED_FMT) return 1;
#else
    if (clockcfg::dateformat != 0) return 1;
#endif
    return 0;
}
''')
    for data, defines in [(None, []), ({}, []),
                          (dict(timezone="CET-1CEST,M3.5.0,M10.5.0/3"),
                           ["-DEXPECTED_TZ=" + literal("CET-1CEST,M3.5.0,M10.5.0/3")]),
                          (dict(ntp="ntp.example.org"), ["-DEXPECTED_NTP=" + literal("ntp.example.org")]),
                          (dict(timezone="UTC0", ntp="192.168.1.1"),
                           ["-DEXPECTED_TZ=" + literal("UTC0"), "-DEXPECTED_NTP=" + literal("192.168.1.1")]),
                          (dict(dateformat="iso"), ["-DEXPECTED_FMT=2"]),
                          (dict(dateformat="mdy"), ["-DEXPECTED_FMT=1"]),
                          (dict(dateformat="dmy"), ["-DEXPECTED_FMT=0"])]:
        if data is not None:
            clock.write_text(json.dumps(data))
        generate_clock(clock, clock_header)
        subprocess.run(["g++", "-std=c++11", "-I", tmp, *defines, str(check), "-o", exe], check=True)
        subprocess.run([exe], check=True)
    for data in ['{"auto_timezone":true}', '{"timezone":"not a zone"}',
                 '{"timezone":"UTC25"}', '{"timezone":"EST5EDT,M13.4.0,M11.1.0"}',
                 '{"timezone":"CET-1CEST,M3.5.9,M10.5.0/3"}', '{', '[]', '{"zone":"x"}', '{"timezone":5}', '{"ntp":""}',
                 '{"timezone":"' + "x"*81 + '"}', '{"ntp":"bad host/name"}', '{"ntp":null}',
                 '{"dateformat":"yyyy"}', '{"dateformat":1}', '{"dateformat":null}']:
        clock.write_text(data)
        try:
            generate_clock(clock, clock_header)
        except ValueError:
            pass
        else:
            raise AssertionError("Invalid clock configuration was accepted: " + data)
print("Clock timezone and NTP configuration checks passed.")

with tempfile.TemporaryDirectory() as tmp:
    product = Path(tmp) / "product.json"
    header = Path(tmp) / "ProductConfig.hpp"
    # No file, and a file with nothing in it, give a build with neither.
    assert generate_product(product, header) == {}
    assert header.read_text().count("nullptr") == 2
    product.write_text("{}")
    generate_product(product, header)
    assert header.read_text().count("nullptr") == 2
    good = dict(update_url="https://updates.example.com/clock/manifest.json", weather_contact="example.com")
    product.write_text(json.dumps(good))
    assert generate_product(product, header) == good
    text = header.read_text()
    assert "nullptr" not in text and literal(good["update_url"]) in text and literal(good["weather_contact"]) in text
    product.write_text(json.dumps(dict(weather_contact="support@example.com")))
    generate_product(product, header)
    assert header.read_text().count("nullptr") == 1
    for data in ['{', '[]', '{"url":"x"}', '{"update_url":5}', '{"update_url":"http://example.com/m.json"}',
                 '{"update_url":"https://example.com"}', '{"update_url":"https://exa mple.com/m.json"}',
                 '{"update_url":"https://example.com/' + "x"*200 + '"}', '{"weather_contact":""}',
                 '{"weather_contact":"two words"}', '{"weather_contact":"a\\"b.com"}', '{"weather_contact":null}']:
        product.write_text(data)
        try:
            generate_product(product, header)
        except ValueError:
            pass
        else:
            raise AssertionError("Invalid product configuration was accepted: " + data)
print("Update address and weather contact configuration checks passed.")
