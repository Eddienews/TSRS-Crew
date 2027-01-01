# TSRS Crew · v0.7.11-beta

TSRS Crew is a desk clock on which a crew of tiny workers climbs ladders, passes glowing bars between them and rebuilds the time every minute. This is its open-source firmware, for a 2.8-inch ESP32 touch display board.

| Feature | What it does |
| --- | --- |
| [Touch menu](#touch-menu) | Tap the clock to change hour format, date format, backlight, theme, crew and alarm. |
| [Languages](#languages) | English, Portuguese and Spanish on every screen. |
| [Night mode](#night-mode) | Dims the screen or switches it off between two hours. A touch lights it. |
| [Wi-Fi setup from a phone](#wi-fi-setup-from-a-phone) | The clock opens its own network and serves a setup page. No app. |
| [Themes and crews](#themes-and-crews) | Four colour themes and three kinds of worker, in any combination. |
| [Alarm](#alarm) | One alarm on the speaker connector, every day, on weekdays or at weekends, with snooze. |
| [Timer and stopwatch](#timer-and-stopwatch) | A countdown of 1 to 99 minutes that rings, and a stopwatch, both shown on the clock face. |
| [Use without Wi-Fi](#use-without-wi-fi) | Set the time and date on the screen. |
| [Battery clock module](#battery-clock-module) | An optional DS3231 keeps the time through a power cut. |
| [Time zone](#time-zone) | With Wi-Fi the clock sets its time and finds its zone. A city can also be chosen on the menu. |
| [Weather](#weather) | The temperature and the sky for the next hour, in the top row. |
| [Night backlight](#night-backlight) | Dims to 8% in a dark room using the on-board light sensor. |
| [One image for both displays](#display-detection) | Reads the display controller at startup. |
| [Updates over Wi-Fi](#updates-over-wi-fi) | Shows a mark when a newer version exists and installs it, signed, from an HTTPS address, with rollback. |

The top row shows the seconds, the weather, a bell while the alarm is set, the date and a Wi-Fi symbol, and a down arrow at the left edge while a newer version is waiting. The symbol pulses amber while joining, is green when connected and grey when offline.

Everything here was developed and checked on one board. See [what has not been verified](#not-yet-verified) before relying on it.

## Hardware

- ESP32-2432S028 "Cheap Yellow Display" with 4 MB of flash, 320×240 resistive touch screen, ILI9341 or ST7789 controller. Tested on a dual-USB HW-458 board with an ST7789.
- Optional speaker on the two-pin **SPEAK** connector, for the alarm.
- Optional [DS3231 clock module](#battery-clock-module).

# Using the clock

## Touch menu

Tap the clock to open the menu. Tap a row to change it. The left button at the bottom moves to the next page and **DONE** closes the menu. It also closes after 20 seconds without a touch. Choices are stored on the clock and survive updates.

| Page | Rows |
| --- | --- |
| SETTINGS | **Language** English, Português or Español. **Hours** 24-hour or 12-hour. **Date** DD/MM/YYYY, MM/DD/YYYY or YYYY-MM-DD. **Light** Auto, Bright or Dim. |
| TIMER | **Minutes** from 1 to 99. **Timer** starts the countdown, or cancels it. **Stopwatch** starts, stops and clears. |
| LOOK | **Theme** and **Crew**, with a preview below. |
| ALARM | **Alarm** on or off. **Hour** and **Minute** with minus and plus buttons. **Sound** plays a short test. |
| RING | **Days** Every day, Mon-Fri or Sat-Sun. **Snooze** Off, 5 min or 10 min. **Tone** Chime or Beeps. |
| NIGHT | **Screen** Normal, Dim or Off between the **From** and **Until** hours. |
| TIME | **Hour** and **Minute** of the clock itself. **Set by** shows Wi-Fi, Hand, Battery or Not set. **Clock chip** shows None, Not set or Running. |
| DATE | **Day**, **Month** and **Year**. |
| ZONE | **Automatic** or one of 52 cities, chosen with **-** and **+**. **Offset** and **Source** show what the clock is using. |
| WEATHER | **Show** Celsius, Fahrenheit or Off. **Now** shows the current reading. Below them is the credit for the data. |
| SYSTEM | **Version**. **Update** checks for a newer version. **Wi-Fi** starts setup after a second tap. **Touch** starts touch calibration. |

In 12-hour mode the tens place is empty before ten o'clock and there is no AM or PM on the clock face. The date format chosen here replaces the build default.

## Languages

**Language** at the top of the first menu page switches every screen between English, Portuguese and Spanish at once: the menu, the startup screen, the alarm, updates and Wi-Fi setup. The choice is stored on the clock. The setup page on the phone follows the phone's language, not the clock's.

- The display font has no accented letters. The clock draws each as its plain letter with a mark added, for lower-case letters only, so titles in capitals are worded without accents.
- All text is in `include/Lang.hpp`, keyed by the English wording. A text missing from the table is shown in English. The host tests check that every translation can be drawn and fits its place on the menu.

## Wi-Fi setup from a phone

A clock with no saved network starts in setup by itself. Otherwise open it from the menu (**Wi-Fi**, twice) or hold **BOOT** for two seconds.

1. The screen shows a QR code, a network name such as `TSRS-9298` and an eight-character password. Scan the code with the phone camera, or join that network by hand.
2. The phone opens the setup page. If it does not, browse to `192.168.4.1`.
3. Pick the home network, enter its password and choose **Connect the clock**.
4. The clock joins the network, saves it and restarts. A wrong password is reported on the page and on the screen, and nothing is saved.

The clock's own network uses WPA2 with a new random password each time, so the home password is not sent over an open network. Setup opened from the menu ends after five idle minutes, on a tap or on a BOOT press. The clock keeps up to eight networks and puts the newest first.

## Themes and crews

Themes are **Site**, **Amber**, **Ice** and **Paper**. Crews are **Builders**, **Robots**, **Astronauts**, **Ants**, **Cats** and **Nori**. The startup, menu and setup screens keep their own colours. Palettes and the first three outfits are tables in `include/Themes.hpp`.

### Your own crew

A crew is a small JSON file in `crews/`: its name in three languages, its colours and a few pictures drawn with letters, one letter a pixel. Copy `crews/ants.json` and change it.

- **head** is up to 16 × 16 pixels. **tail** (up to 8 wide and 12 tall) and **badge** (up to 8 × 8) are optional. Draw them facing right.
- **members** gives the crew up to six workers with other colours.

Check the files and write `include/CustomCrews.hpp`, then see the crew on a computer with the clock's own drawing code:

```sh
python3 tools/make-crew.py
mkdir -p .build
g++ -std=gnu++11 -O2 -o .build/crew-preview tools/crew-preview.cpp
.build/crew-preview sheet Ants | ffmpeg -y -f rawvideo -pix_fmt rgb24 -s 320x240 -i - -vf scale=1280:-1:flags=neighbor .build/ants.png
.build/crew-preview scene Ants 0 959 1000 7 | ffmpeg -y -f rawvideo -pix_fmt rgb24 -s 320x240 -r 30 -i - -vf scale=1280:-1:flags=neighbor -pix_fmt yuv420p .build/ants.mp4
```

The sheet shows every pose on the four themes. The scene takes a theme number, two times and a seed. Build the firmware afterwards to use the crew on a board.

## Alarm

The board has an amplifier on GPIO26 and a two-pin **SPEAK** connector, but no speaker. Fit one, then use **Sound** on the ALARM page to check it.

Hold a minus or plus button to keep it moving.

The alarm rings at the chosen time while it is on, on the days chosen on the RING page: every day, Monday to Friday, or Saturday and Sunday. A bell appears in the header. The backlight goes to full while it rings, and it stops by itself after two minutes.

**Tone** on the RING page chooses the sound. **Chime** is two falling notes every two seconds that start quietly and reach full loudness after 45 seconds. **Beeps** is four high beeps a second at full loudness from the start. **Sound** on the ALARM page plays a sample of the chosen one.

With **Snooze** set, the ringing alarm takes the screen and shows two buttons. **SNOOZE**, the left half of the screen, silences it for five or ten minutes, as often as wanted. **STOP**, the right half, ends it until the next alarm time. A BOOT press also ends it, and switching the alarm off on the menu cancels a snooze. With **Snooze** off there is no such screen and a tap anywhere stops the alarm.

There is no volume setting and no choice of single days. Minutes are set in steps of five. The clock must have its time, from Wi-Fi or [set by hand](#use-without-wi-fi), since it was powered on.

## Timer and stopwatch

The TIMER page is the second in the menu. Set **Minutes**, then tap **Timer**. The row counts down, and with the menu closed the countdown takes the place of the date in the top row. When it reaches zero the clock rings with the alarm's sound and shows a **STOP** button across the screen. A tap anywhere or a BOOT press stops it, and it stops by itself after two minutes. Tapping **Timer** while it counts cancels it.

**Stopwatch** starts on the first tap, stops on the second with the time still showing, and clears on the third. It too takes the place of the date. If both run, the top row shows the timer.

- Both are lost if the clock loses power. Setting the clock does not disturb them.
- A clock that has no time yet still counts and rings, but shows the countdown only on the TIMER page.

## Night mode

The NIGHT page dims the screen or switches it off between two hours each day, 22 to 07 unless changed. **Dim** holds the low backlight level whatever the room light. **Off** switches the backlight off, and a touch lights the screen dimly for ten seconds without opening the menu. A second touch while it is lit opens the menu.

- A ringing alarm lights the screen fully until it stops.
- The clock must have the time. Until it does, night mode does nothing.
- Equal **From** and **Until** hours give no night at all.

## Use without Wi-Fi

A clock with no saved network shows the setup screen. Tap it to do without Wi-Fi. The clock remembers that choice and stops offering setup at startup. **Wi-Fi** on the SYSTEM page still opens it later.

A clock that has no time shows **TAP TO SET THE TIME**, and a tap opens the TIME page. Set the hour and minute there and the date on the next page. Each change takes effect at once. Changing the minute starts it at zero seconds, so press at the turn of a minute on another clock to match it.

- The board has no clock battery. Without a [battery clock module](#battery-clock-module), the time must be set again after any loss of power. The TIME and DATE pages then start from the last time the clock stored, which it does when the menu closes and once an hour.
- Nothing corrects the clock, so it drifts. How much has not been measured.
- Daylight saving is not applied on a clock that has never been online.
- While Wi-Fi is connected the network sets the time and these rows cannot be changed.
- Years run from 2025 to 2037.

`crew_auto_nowifi` is a bench build that ignores the saved networks, for trying this on a board that has one.

## Battery clock module

A DS3231 module on the four-pin connector that carries GPIO22 and GPIO27 lets the clock start with the right time, with or without Wi-Fi.

| Module | Board |
| --- | --- |
| VCC | 3.3V |
| GND | GND |
| SDA | GPIO27 |
| SCL | GPIO22 |

The pins are `CREW_RTC_SDA` and `CREW_RTC_SCL`. No setting is needed. The clock looks for the module at startup and **Clock chip** on the TIME page shows what it found.

- The module is set whenever the network sets the clock and whenever the time is changed on the menu. A module fitted to a clock with neither shows **Not set** until one of them happens.
- At startup the clock takes the module's time and **Set by** shows Battery. The network takes over again when it answers.
- The module holds UTC. The clock stores the zone's offset when the network gives it and uses that offset after a start from the module. A daylight saving change during a power cut is therefore missed until the network answers. A clock that was never online has no offset, and the module holds the time as it was set.
- A module whose battery ran out reports that, and the clock asks for the time again.

This was written from the DS3231 data sheet and has run only on a board with no module fitted, where it reports None and the clock is unaffected. It has not been tried with a real module.

## Time zone

With Wi-Fi the clock takes its time from [Google Public NTP](https://developers.google.com/time) when it connects and then about every three hours. It then asks [ipwho.is](https://ipwhois.io/documentation) over HTTPS which time zone its public address is in, and roughly where, and applies that zone's daylight saving rules from a table built into the firmware. The service sees the public IP address and nothing else about the clock.

The ZONE page of the menu replaces the lookup with a chosen city. The choice is stored on the clock, its daylight saving rules come from the same built-in table, and the clock no longer asks ipwho.is. **Automatic** returns to the lookup.

- A VPN or a mobile provider can place the clock in the wrong zone. Choose the city on the ZONE page.
- Changing the zone moves the time on a clock set by Wi-Fi or by its battery module. A clock set by hand keeps the time on its face.
- Until the lookup answers, and if it fails, the clock uses America/New_York. It tries again after ten minutes.
- The time service and the zone lookup are free services with no guarantee of availability. The clock keeps running on its own if either is unreachable.
- To fix the zone, the time server or the default date format at build time, create `clock.local.json` beside `platformio.ini`. [clock.example.json](clock.example.json) shows the three settings. `timezone` is a POSIX TZ rule such as `BRT3` or `EST5EDT,M3.2.0,M11.1.0`.

## Weather

Between the seconds and the bell, the top row shows a symbol for the sky over the next hour and the air temperature in whole degrees. The forecast is data from [MET Norway](https://api.met.no/), under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), and the WEATHER page carries that credit. **Show** on the same page chooses Celsius or Fahrenheit, or switches the weather off, after which the clock no longer asks for it.

The place is the city chosen on the ZONE page. In **Automatic** it is where ipwho.is places the clock's public address. The city named UTC has no place, so no weather. A VPN gives the weather of wherever it comes out.

- The clock asks once after it comes online and then about every three hours, at a time that differs from clock to clock and never in the first minute of an hour. After a failure it asks again in half an hour, and after a refusal it waits a day. A reading older than nine hours is no longer shown.
- Each request carries the place to two decimals, about a kilometre, and names the firmware and a contact, as the service's [terms](https://api.met.no/doc/TermsOfService) require. MET Norway sees the clock's public address with it.
- The contact is `weather_contact` in `product.local.json`, which is not part of this repository. **Whoever builds this firmware names their own site or address there**, after reading and accepting the terms, which ask for that to be done by a person. Without it the build has no weather. See [Your own build](#your-own-build).
- The service is free, has no guarantee of availability and offers none.

# Building the firmware

## Build and install

`crew_auto` is the TSRS Crew firmware. PlatformIO 6.2.0 is pinned and needs an older Python. 3.9 works.

```sh
python3 -m venv .venv
.venv/bin/python -m pip install platformio==6.2.0
export PLATFORMIO_CORE_DIR="$PWD/.pio-core"
.venv/bin/pio run -e crew_auto
.venv/bin/pio test -e native
.venv/bin/pio run -e crew_auto -t upload --upload-port "$PORT"
```

- Uploading replaces whatever firmware the board has. To keep a copy, read the whole 4 MB flash with esptool first. [SEGMENTCREW.md](SEGMENTCREW.md#usb-and-first-flash) has a step-by-step procedure.
- The first installation must be a full one over USB, this upload or the [browser installer](#browser-installer), because the firmware uses its own partition table with two application slots. Later versions can arrive [over Wi-Fi](#updates-over-wi-fi).
- On macOS with a CH340 adapter, set `upload_speed = 115200` in the `[hardware]` section of `platformio.ini` if uploads fail.
- Saved Wi-Fi networks and menu choices survive an upload.
- The version shown on the startup screen and the SYSTEM page comes from `CREW_VERSION` in `platformio.ini`.
- The serial log is at 115200 baud. A good start prints `TSRS Crew v... strip=ready`.

## Your own build

Two things belong to whoever makes a build and are kept out of this repository: where its clocks look for updates, and the contact they give the weather service. Copy [product.example.json](product.example.json) to `product.local.json`, which git ignores, and put your own values in it:

```json
{
  "update_url": "https://updates.example.com/clock/manifest.json",
  "weather_contact": "example.com"
}
```

Both are optional. Without `update_url` the clock has no updates over Wi-Fi, and without `weather_contact` it has no weather. The build log prints what it used, as `Updates from: ...` and `Weather contact: ...`.

- `update_url` must be an HTTPS address of a manifest you publish. See [Updates over Wi-Fi](#updates-over-wi-fi).
- `weather_contact` is a site or an e-mail address where the makers of the build can be reached. See [Weather](#weather).
- `update-key.pub.pem` in this repository is the key the project's own releases are signed with. For updates of your own, create your own key pair as described under [Signing](#signing), which replaces that file. Without the matching private key, a build that keeps it can never accept an update.

## Touch calibration

The touch controller reports raw values that differ between boards, so each clock can be calibrated by its owner. **Touch** on the SYSTEM page shows four crosses to press, one in each corner. Holding a finger anywhere on the screen for ten seconds starts the same thing, which works however far out the touch is. The result is stored on the clock, survives updates and replaces the value the firmware was built with.

- Presses that do not agree with each other, such as a missed cross, are refused and asked for again, three times at most. Then the clock keeps what it had.
- With no press for 30 seconds it gives up and changes nothing.

The value built into the firmware is the starting point for a clock that was never calibrated. `CREW_TOUCH_CALIBRATION` in `platformio.ini` holds the raw readings at the left, right, top and bottom edges, then whether the controller's two channels are exchanged. To measure a board, upload `crew_auto_calibrate`, press the four crosses it shows and read the `Calibrate target` lines at 115200 baud. The crosses sit 20 pixels in from each edge, so extend the readings outwards by 20 pixels to get the edge values.

## Display detection

Before the display library starts, the clock sends the read-ID command (0x04). An answer of `85 85 52` or `81 81 b3` means ST7789. The second value comes from the dual-USB board used for testing and is not the one usually documented. Any other answer is treated as ILI9341. The serial log prints the raw reply as `Panel ... detected, RDDID miso=...`, which helps with a display that is recognised wrongly.

## Night backlight

The light sensor on GPIO34 barely reacts in a lit room. On the test board it read 75 mV with the lights on and 220 mV with them off, so the clock switches between two levels and does not follow a curve. It goes to the night level at 172 mV and returns below 160 mV. A change must hold for 1.5 seconds and then fades in about a second. The limits and the night level are `CREW_LIGHT_NIGHT_MV`, `CREW_LIGHT_DAY_MV` and `CREW_LIGHT_NIGHT_PERCENT` in `platformio.ini`.

## Updates over Wi-Fi

**Update** on the SYSTEM page looks for a newer version, shows it and installs it when asked.

The clock also looks by itself: two minutes after it comes online, then once a day at a time that differs from clock to clock, and again after an hour if the look failed. When a newer, correctly signed version is there, a down arrow appears at the left of the top row and **Update** reads **Available**. Nothing is downloaded or installed until the owner asks. The update site therefore sees each clock's public address about once a day. There is no setting to switch this off.

`crew_auto_old` is a bench build that claims version 0.0.1 and looks after twenty seconds, for seeing the arrow without publishing anything.

The address is `update_url` in `product.local.json`, which is not part of this repository. See [Your own build](#your-own-build). It is built into the firmware, so it has to keep working for as long as clocks running that build should receive updates. A build without it reports that no update server is set.

The address must use HTTPS and point to a manifest in the ESP Web Tools format. The clock uses the `ESP32` build, takes the part at offset 65536 as the application and requires a `sha256` field on it:

```json
{
  "name": "Clock",
  "version": "0.7.1",
  "builds": [{
    "chipFamily": "ESP32",
    "parts": [
      {"path": "071-bootloader.bin", "offset": 4096},
      {"path": "071-partitions.bin", "offset": 32768},
      {"path": "071-boot_app0.bin", "offset": 57344},
      {"path": "071-firmware.bin", "offset": 65536,
       "sha256": "0000000000000000000000000000000000000000000000000000000000000000",
       "signature": "3045..."}
    ]
  }]
}
```

`path` is relative to the manifest or a full HTTPS address. [Signing](#signing) fills in `sha256` and `signature`. For an unsigned build, get the checksum with `shasum -a 256` on the application file.

- Only a version strictly higher than the running one is installed. Text after the numbers is ignored, so `0.7.1-beta` and `0.7.1` count as the same version.
- The image is written to the idle slot. The clock switches to it only if its SHA-256 matches the manifest.
- A new image is on probation until the clock has joined Wi-Fi and synchronised its time. If it fails to start, or the clock is restarted before then, the previous version comes back.
- Each slot holds 2,031,616 bytes. `crew_auto` uses about 59% of that.

### Signing

A build that finds `update-key.pub.pem` in the project root accepts an update only if the manifest also carries a `signature` made with the matching private key. The signature covers the version and the checksum together, and the clock checks it before downloading anything. An unsigned or wrongly signed manifest is refused, even from the right address. The build log says which applies: `Updates: signature required, key ...` or `Updates: NOT SIGNED`.

Create the key pair once, before installing the firmware on any clock you mean to update later:

```sh
tools/sign-update.py keygen
```

This writes the private key to `private/update-key.pem`, which git ignores, and the public key to `update-key.pub.pem`. Clocks trust the public key they were built with and nothing replaces it later. Keep a backup of the private key. Without it those clocks can never be updated again, and anyone who obtains it can update them.

For each release:

1. Raise `CREW_VERSION` in `platformio.ini` and build `crew_auto`.
2. Run `tools/make-release.py release`, naming a new or empty folder. It copies the four images under names that carry the version, writes `manifest.json`, signs it, and adds the [installer page](#browser-installer).
3. Upload the images first and `manifest.json` last, to the update site.

Images are cached on the way to the clock, which is why each release has new file names. The signing needs `openssl`. The key is ECDSA P-256. `tools/sign-update.py sign` signs a manifest written by hand.

Without `update-key.pub.pem` the clock relies on HTTPS and the checksum alone. Then anyone who controls the address controls the clocks that use it.

Version 0.7.1 was published this way and installed from that page, then named ABOUT, of a clock running 0.7.0, which confirmed it after restarting.

Bench builds exercise this path against the installer files SegmentCrew publishes, trusting a separate key in `tools/bench-update-key.pub.pem`: `crew_ota_test` installs a signed image, `crew_ota_wrong` is signed for a checksum the download does not match, `crew_ota_badsig` carries a signature made for something else, `crew_ota_unsigned` carries none, and `crew_ota_crash` stops at startup to trigger rollback. Only the first may install.

## Browser installer

[installer/index.html](installer/index.html) is a page that writes the firmware to a board over USB from Chrome or Edge on a computer, with nothing to install. It uses [ESP Web Tools](https://esphome.github.io/esp-web-tools/) and reads the same `manifest.json` as the clocks, so one upload serves both. The page follows the browser's language: English, Portuguese or Spanish.

`tools/make-release.py` puts the page in the release folder. The page also needs ESP Web Tools 10.5.2 beside it, in a folder named `esp-web-tools-10.5.2`:

```sh
npm pack esp-web-tools@10.5.2
tar xzf esp-web-tools-10.5.2.tgz
cp -R package/dist/web release/esp-web-tools-10.5.2
cp package/LICENSE release/esp-web-tools-10.5.2/
```

- The page must be served over HTTPS, which browsers require for USB access.
- A board that already runs the firmware keeps its Wi-Fi and settings, unless the person installing chooses to erase the device.
- The page's link to the source code points at this repository. Change it in a page of your own.

## Not yet verified

- The browser installer from start to finish. Its files were written to a board with esptool and the page was opened in Chrome, but nobody has yet pressed its button with a board attached.
- An ILI9341 display. Detection falls back to it and uses the library's own sequence, but neither the picture nor the touch orientation has been checked on one.
- Other units. The light limits and the built-in touch calibration come from a single board. Owners can calibrate touch themselves, but the light limits are fixed.
- A real DS3231 module. See [Battery clock module](#battery-clock-module).
- The hand-set clock's drift over days, and a real board that has never had a network. The bench build only ignores the one it has.
- A half-lit room. Readings between the two light limits keep the current level.
- Third-party terms in writing. MET Norway states its data may be used for any purpose with credit, and asks direct use from many clients to stay moderate. Google states its time service may be used in commercial products. ipwho.is allows 1,000 requests a day per address on its free endpoint and advertises commercial use of it, but its terms speak of personal or internal business use. Anyone handing out clocks in number should ask them first.

# Credits and license

TSRS Crew is built on [SegmentCrew](https://github.com/pcupit/SegmentCrew) v0.6.2-beta by Peter Cupit and contributors, which provides the clock animation and the firmware this work started from. That code is used under the [MIT license](LICENSE), and the changes and additions made for TSRS Crew are copyright of [NorthWind Lab](https://northwindlab.com) and offered under the same license. Its own documentation is kept in [SEGMENTCREW.md](SEGMENTCREW.md), and its build environments and tools remain in this repository. Its browser installer and published firmware are not included. Libraries and their licenses are listed in [THIRD_PARTY.md](THIRD_PARTY.md), with the license texts in [NOTICES.txt](NOTICES.txt).
