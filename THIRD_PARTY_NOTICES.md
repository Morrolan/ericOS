# Third-party notices

ericOS is made of its own source code and several libraries. The two have different
licences.

## Source code in this repository

The ericOS code is under the [MIT License](LICENSE). It is based on
[ericOS](https://github.com/eric-o-s/ericOS) v1.6 by DeLaCruz Systems, released under the
same licence. This is an independent version, not affiliated with or endorsed by the
original author.

`EricOS/src/peanut_gb.h` is Peanut-GB, MIT, Copyright (c) 2018-2023 Mahyar Koshkouei,
with portions from SameBoy, Copyright (c) 2015-2019 Lior Halphon. Its notices are kept in
the file.

## The compiled firmware (UF2)

The UF2 contains BackgroundAudio and libmad, which are under the GNU General Public
License. The compiled firmware as a whole is therefore distributed under the
**GNU General Public License, version 3** ([`licenses/GPL-3.0.txt`](licenses/GPL-3.0.txt)),
with no warranty.

### Getting the source

The source for each release is this repository at that release's tag, plus the library
versions below. Each release also has an `ericOS-<version>-source.zip` attached, holding
the repository and the three Arduino libraries. `README.md` has the build instructions.

| Component | Version | Licence | Source |
|---|---|---|---|
| BackgroundAudio, Copyright (c) 2024 Earle F. Philhower, III | 1.4.4 | [GPL-3.0-or-later](licenses/GPL-3.0.txt) | [earlephilhower/BackgroundAudio](https://github.com/earlephilhower/BackgroundAudio) |
| libmad, Copyright (c) 2000-2004 Underbit Technologies, Inc. | in BackgroundAudio | [GPL-2.0-or-later](licenses/libmad-COPYING.txt) | in BackgroundAudio |
| GFX Library for Arduino | 1.6.9 | [BSD](licenses/GFX_Library_for_Arduino.txt) | [moononournation/Arduino_GFX](https://github.com/moononournation/Arduino_GFX) |
| TJpg_Decoder and TJpgDec | 1.1.0 | [FreeBSD and TJpgDec](licenses/TJpg_Decoder.txt) | [Bodmer/TJpg_Decoder](https://github.com/Bodmer/TJpg_Decoder) |
| Arduino-Pico core and ArduinoCore-API | 6.1.1 | [LGPL-2.1](licenses/LGPL-2.1.txt) | [earlephilhower/arduino-pico](https://github.com/earlephilhower/arduino-pico/tree/6.1.1) |

These come with the Arduino-Pico core:

| Component | Licence |
|---|---|
| Raspberry Pi Pico SDK | [BSD-3-Clause](licenses/pico-sdk.txt) |
| CYW43 Wi-Fi driver and firmware | [Raspberry Pi licence](licenses/cyw43-driver.txt): for Raspberry Pi chips only |
| lwIP | [BSD](licenses/lwIP.txt) |
| BearSSL | [MIT](licenses/BearSSL.txt) |
| TinyUSB | [MIT](licenses/TinyUSB.txt) |
| SdFat | [MIT](licenses/SdFat.txt) |
| newlib | [BSD and similar](licenses/newlib.txt) |
| GCC runtime libraries | GPL-3.0 with the GCC Runtime Library Exception |

BackgroundAudio's source also includes an AAC decoder (Helix, RPSL) and eSpeak NG.
Neither is used by ericOS or linked into the firmware.
