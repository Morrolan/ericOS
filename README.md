# ericOS

Firmware for the **E.R.I.C. handheld** (RP2350 / Pico 2W).

This is the community-facing release snapshot: the verified firmware image and the
first-party source needed to study or rebuild it. It contains no development history,
old snapshots, or machine-specific paths.

**License:** [MIT](LICENSE). The project is licensed to make study, modification and
contribution straightforward for the community.

## Verified release

| | |
|---|---|
| Version | v1.7 |
| Firmware | [`firmware/ericOS-v1.7.uf2`](firmware/ericOS-v1.7.uf2) |
| SHA-256 | `da7eadfe57d502e16b4463dddb6e728bd50cf846237d51e9197126ed5fba9271` |
| UF2 | 3,146 blocks, 805,376 B payload |
| Flash range | `0x10000000..0x100c4a00` (RP2350_RISCV) |
| Program | 771,932 B (24%) |
| Static RAM | 418,912 B (79%), 105,376 B free |
| License | [MIT](LICENSE) |

Every v1.6 feature was confirmed on hardware: **S.O.U.N.D.**, **R.A.D.I.O.**,
**F.I.L.E.S.**, **G.A.M.E.**, **S.T.O.R.M.**, **T.R.A.C.K.S.**, image viewing, A.D.D.,
and phone file transfer.

v1.7 adds settings (brightness, keyboard light, volume, screen dimming, screen colour,
CRT scanlines, a rolling scanline, start-up sound and key clicks), a battery and SD
card status, a status-bar clock, Wi-Fi and radio stations from the SD card, radio
playlists and now-playing titles, and W.E.B. Not yet confirmed on hardware in v1.7:
the rolling scanline, the key clicks, the low-battery warning, and G.A.M.E. in the new
screen colours. Full details are in [`CHANGELOG.md`](CHANGELOG.md).

## Install

1. Hold **BOOTSEL** while powering the board, then connect USB.
2. Copy `firmware/ericOS-v1.7.uf2` to the board's USB drive.
3. Eject the drive. The board reboots into ericOS automatically.

To verify the image before copying:

```sh
python3 verify_uf2.py firmware/ericOS-v1.7.uf2
```

## What is inside

| Path | Contents |
|---|---|
| `firmware/` | The verified UF2 release image |
| `EricOS/` | Arduino sketch and first-party C++ sources |
| `EricOS/src/` | `.cpp` / `.h` files for the apps, audio, Wi-Fi, weather, DAW and UI |
| `EricOS/libraries/EricAudioCompat/` | Local compatibility shim for the audio API |
| `build.sh` | Compile, verify and optionally deploy |
| `verify_uf2.py` | UF2 structure validator |
| `LICENSE` | MIT license for the ericOS project code |

Third-party libraries are intentionally not bundled. Install them separately as described
under [Building from source](#building-from-source).

## Apps

- **S.O.U.N.D.** — local MP3 playback from SD card.
- **R.A.D.I.O.** — internet radio; 20 built-in stations, editable in `/ERIC/RADIO.CFG`.
  Shows the current song when the station sends one. Plays `http://` and `https://` MP3 streams.
- **F.I.L.E.S.** — browse the SD card, open images and text files.
- **G.A.M.E.** — Game Boy cartridge emulation with a Quick Menu overlay. Battery saves go to
  `/ERIC/SAVES/` a couple of seconds after the game saves, as well as on exit, so a flat
  battery or a reset doesn't lose progress.
- **S.T.O.R.M.** — *Standard Temperature & Overcast Radar Module*. City lookup and a
  seven-day forecast using the keyless Open-Meteo endpoints. A real clock is required for
  certificate validation, so the firmware starts NTP before each weather request.
  Press **U** on the forecast to switch between °F with mph and °C with km/h; the choice is saved in
  `/ERIC/WEATHER.CFG`.
- **T.R.A.C.K.S.** — a 6-track, 16-step sequencer with a dedicated synth PWM output.
- **A.D.D.** — arithmetic decoder/device with a clipped function graph.
- **W.E.B.** — a basic text browser for plain-HTTP pages: tags are stripped and the text
  wraps to the screen. UP/DOWN scroll a line, LEFT/RIGHT a screen. No `https://`.
- **W.I.F.I.** — network setup and phone file transfer.

## Phone file transfer

From **W.I.F.I.**, press **F** to start the transfer hotspot:

| Setting | Value |
|---|---|
| SSID | `ERIC-Files` |
| Password | `eosfiles` |
| Browser | `http://192.168.4.1` |

Uploads land in `/ERIC/INBOX/`. The hotspot runs in `WIFI_AP_STA` mode, so **R.A.D.I.O.**
keeps its own station connection. Pressing **Back** stops the web service but leaves the
access point associated for a quick return; it shuts down after three idle minutes.

These are the defaults, shared by every device and published here on purpose. To use your
own, edit `/ERIC/HOTSPOT.CFG` on the SD card (it is created with the defaults the first
time the hotspot starts):

```
SSID=ERIC-Files
PASSWORD=eosfiles
```

The hotspot is always WPA2, so the password must be 8-63 characters; an invalid value
falls back to the default. Changes apply the next time the hotspot starts, and the
**W.I.F.I.** transfer screen shows the values in use.

## Diagnostics

To help track down crashes, ericOS keeps two logs on the SD card:

| File | Contents |
|---|---|
| `/ERIC/BOOT.LOG` | One line per boot with the reset reason (`POWER ON`, `WATCHDOG`, `BROWNOUT`, ...). After a watchdog or software reset it adds the previous run's uptime, open app and free heap. |
| `/ERIC/HEARTBT.LOG` | A line every minute: uptime, open app, free heap and lowest free heap. Rotated to `HEARTBT.OLD` at 64 KB. |

**S.Y.S.T.E.M.** shows the last reset reason, uptime and heap. To turn a freeze into a
logged reboot, create `/ERIC/DIAG.CFG` containing `WATCHDOG=1`. It enables a 16 s
hardware watchdog, so leave it off for normal use: joining Wi-Fi by hand can block
longer than that and would reboot the device.

## Radio stations

The first time R.A.D.I.O. opens with an SD card in, it writes the built-in list to
`/ERIC/RADIO.CFG`. Edit that file to add, remove or reorder stations, one per line.
There is no set limit: the list grows until memory runs out, and each station takes
roughly its line length in bytes.

```
# NAME | GENRE | URL
SOMAFM GROOVE SALAD | AMBIENT / DOWNTEMPO | http://ice1.somafm.com/groovesalad-128-mp3
```

The genre is optional (`NAME | URL`). Names and genres longer than 31 characters are cut,
and lines longer than 511 characters are skipped. In the list, UP/DOWN move one station
and LEFT/RIGHT a screenful. The list is read again each time R.A.D.I.O. opens.
Delete the file to get the built-in list back. Without a card the built-in list is used.
R.A.D.I.O. opens on the station you last tuned (it's kept by name in
`/ERIC/LASTSTN.CFG`); press ENTER to play it.

| Station | Genre | Stream |
|---|---|---|
| 2000 FM | Hip-hop / R&B | `http://bigrradio.cdnstream1.com/5105_128` |
| 181.FM True R&B | R&B / soul | `http://listen.181fm.com/181-rnb_128k.mp3` |
| 181.FM The Box | Urban / hip-hop | `http://listen.181fm.com/181-thebox_128k.mp3` |
| Radio ABF | House / techno | `http://stream.radioabf.com:8000/abf-sd.mp3` |
| SomaFM Beat Blender | Deep house / downtempo | `http://ice1.somafm.com/beatblender-128-mp3` |
| SomaFM Groove Salad | Ambient / downtempo | `http://ice1.somafm.com/groovesalad-128-mp3` |
| SomaFM Drone Zone | Atmospheric ambient | `http://ice1.somafm.com/dronezone-128-mp3` |
| SomaFM DEF CON Radio | Electronic | `http://ice1.somafm.com/defcon-128-mp3` |
| SomaFM Secret Agent | Lounge / spy jazz | `http://ice1.somafm.com/secretagent-128-mp3` |
| SomaFM Underground 80s | Synthpop / new wave | `http://ice1.somafm.com/u80s-128-mp3` |
| SomaFM Indie Pop Rocks! | Indie pop | `http://ice1.somafm.com/indiepop-128-mp3` |
| Radio Paradise Main Mix | Eclectic | `http://stream.radioparadise.com/mp3-192` |
| Radio Paradise Rock Mix | Rock | `http://stream.radioparadise.com/rock-192` |
| Radio Paradise Mellow Mix | Mellow / acoustic | `http://stream.radioparadise.com/mellow-192` |
| Radio Paradise Global Mix | World | `http://stream.radioparadise.com/global-192` |
| 181.FM Awesome 80s | 80s hits | `http://listen.181fm.com/181-awesome80s_128k.mp3` |
| 181.FM 90s Alternative | 90s alternative | `http://listen.181fm.com/181-90salt_128k.mp3` |
| 181.FM Classical | Classical | `http://listen.181fm.com/181-classical_128k.mp3` |
| FIP (Radio France) | Eclectic | `http://icecast.radiofrance.fr/fip-midfi.mp3` |
| WFMU Freeform Radio | Freeform | `http://stream0.wfmu.org/freeform-128k.mp3` |

Streams must be MP3, over `http://` or `https://`. The decoder is MP3-only, so AAC, Ogg and
HLS streams won't play. `https://` streams are encrypted, but the server's certificate isn't
checked (there is no certificate store on the device), and they need roughly 20 KB more
memory while playing, so the built-in stations stay on `http://`. A URL can also be a `.pls` or `.m3u`
playlist, or one that redirects: R.A.D.I.O. follows up to four redirects, including between
`http://` and `https://`, and tries each entry of a playlist in turn until one answers with MP3. Lines that don't
fit are skipped, and the radio screen says how many.

## Clock

Once Wi-Fi is connected, the status bar shows the time, set over NTP. It shows UTC
until you choose a time zone: on the settings page (TIME ZONE, from 25 places west to
east, and CLOCK for 12- or 24-hour time), or in `/ERIC/CLOCK.CFG` (created the first
time the card is read) as a POSIX TZ string, which carries the daylight-saving rules.
A zone written by hand that isn't in the list shows as CUSTOM, and is kept unless you
pick another:

```
TZ=GMT0BST,M3.5.0/1,M10.5.0
24H=1
```

The file lists common zones. `24H=0` switches to a 12-hour clock. Changes apply at the
next boot.

## Updates

**S.Y.S.T.E.M.** shows the firmware version. Press **U** there to ask GitHub for the newest
release (Wi-Fi needed; it takes a few seconds). If there is a newer one, the page shows its
version and where to get it: `github.com/Morrolan/ericOS/releases`. Nothing is downloaded;
flash the new UF2 as usual. The repository checked is `EricConfig::UpdateRepo` in
`eric_config.h`, next to the version number (`EricConfig::FirmwareVersion`).

## Settings

**S.Y.S.T.E.M.** → ENTER opens the settings: screen brightness, keyboard light, volume and
how long the screen waits before dimming (1, 2, 5, 10 or 30 minutes, or never), the
screen colour, CRT scanlines, the start-up sound, key clicks, the time zone and 12- or
24-hour clock. The page scrolls; arrows at the right show more rows. The battery level is
shown there too. BACK saves them to `/ERIC/SETTINGS.CFG` (the clock to `/ERIC/CLOCK.CFG`):

```
BRIGHTNESS=6
KEYLIGHT=0
VOLUME=8
DIM=2
COLOUR=GREEN
SCANLINES=OFF
ROLLSCAN=0
BOOTSOUND=1
KEYCLICK=0
```

The screen colour copies the phosphor of an old monochrome monitor: GREEN (the
original look), AMBER, WHITE or CYAN. Every colour on screen, the Game Boy palette
included, is a brightness of the one chosen. LEFT/RIGHT on that row recolours the
page straight away.

CRT scanlines draw every other screen row darker, like an old tube: OFF, FAINT,
LIGHT or HEAVY. They cover every screen and the Game Boy picture; photos in the image viewer
are shown without them.

The rolling scanline is a faint bright band that sweeps down the screen every few
seconds, like the refresh bar on a filmed CRT. There's no copy of the screen in
memory, so it reads the rows under the band back from the display and restores them
as it moves; at start-up E.R.I.C. checks the display can do that, and the settings
row shows DISPLAY CAN'T READ if not. It pauses in G.A.M.E. and while the screen is
dimmed.

The start-up sound is a short rising beep, like an old terminal's self-test; key
clicks tick on every key press except in a running game. Both follow the volume,
and stay quiet while S.O.U.N.D., R.A.D.I.O. or T.R.A.C.K.S. are playing.

A dimmed screen wakes on the next key, and that key does nothing else. The screen
doesn't dim while a game is running. At 10% battery or less a warning replaces the
footer for a few seconds; it appears once, and again only after charging.

The keyboard light, battery and dimming need the newer keyboard-controller firmware
(April 2025 or later); the settings page says when the controller needs updating.

## T.R.A.C.K.S. keys

| Key | Function |
|---|---|
| SPC | Play / stop |
| ENT | Toggle the step at the cursor |
| +/-, `]`, `[` | Change note (octaves 1-6) |
| `,`, `.`, `<`, `>` | Change BPM (40-200) |
| LEFT / RIGHT | Move the cursor |
| UP / DOWN | Switch track |
| BACK | Stop playback |

The 16 x 6 grid is centred on the visible 320 x 320 panel. Only the changed cell or step
indicator is repainted during editing.

## Building from source

Use the pinned toolchain for a reproducible image:

| Component | Version |
|---|---|
| `arduino-cli` | 1.5.1 or newer |
| Core `rp2040:rp2040` | 6.1.1 |
| `GFX Library for Arduino` (Arduino_GFX) | 1.6.9 |
| `BackgroundAudio` | 1.4.4 |
| `TJpg_Decoder` | 1.1.0 |
| `EricAudioCompat` | bundled in `EricOS/libraries/` |

Newer library versions usually build, but can produce a different binary.

`arduino-cli` ignores libraries inside a sketch folder, so the shim must also be visible
from the Arduino libraries directory. That directory is `~/Arduino/libraries` on Linux and
`~/Documents/Arduino/libraries` on macOS; `arduino-cli config get directories.user` prints
the base folder on any system:

```sh
arduino-cli core update-index --additional-urls \
  https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json
arduino-cli core install rp2040:rp2040@6.1.1 --additional-urls \
  https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json
arduino-cli lib install "GFX Library for Arduino@1.6.9" "BackgroundAudio@1.4.4" "TJpg_Decoder@1.1.0"

LIBDIR="$(arduino-cli config get directories.user)/libraries"
mkdir -p "$LIBDIR"
ln -s "$PWD/EricOS/libraries/EricAudioCompat" "$LIBDIR/EricAudioCompat"

./build.sh
```

`build.sh` uses the FQBN
`rp2040:rp2040:rpipico2w:flash=4194304_1048576,freq=200,opt=Optimize2` and verifies the
resulting UF2. To flash directly, put the board into BOOTSEL mode and run:

```sh
RPI_RP2=/path/to/board ./build.sh --deploy
```

Different library or compiler versions can produce a different binary. Compare SHA-256
hashes rather than file sizes when identifying a build.

To cut a release, save the compile output, copy the UF2 into `firmware/` under its
version name, and let `verify_uf2.py` print the rows of the table under
[Verified release](#verified-release):

```sh
./build.sh | tee build.log
python3 verify_uf2.py --markdown --version v1.7 --build-log build.log firmware/ericOS-v1.7.uf2
```

GitHub Actions (`.github/workflows/build.yml`) runs `build.sh` on every pull request and
push to `main`, and keeps the UF2 and its SHA-256 as a downloadable artifact on the run.
Pushing a `v*` tag also attaches the UF2 to that tag's GitHub release.

## License and attribution

The ericOS project code is released under the **MIT License**; see [`LICENSE`](LICENSE).
MIT is used deliberately: it permits reuse, modification and redistribution with minimal
restriction, it is compatible with the MIT-licensed Peanut-GB and SameBoy portions below,
and it does not require derivative projects to adopt the same license. As with all MIT
software, it is provided without warranty and does not restrict commercial use.

`EricOS/src/peanut_gb.h` is Peanut-GB, MIT-licensed, Copyright (c) 2018-2023 Mahyar
Koshkouei. It includes portions derived from SameBoy, Copyright (c) 2015-2019 Lior
Halphon. The upstream notice is preserved in that file.

The separately installed libraries keep their own licenses and are not redistributed here.
