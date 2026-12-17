# Changelog

## v2.0

The first independent release, maintained by Morrolan and based on ericOS v1.6 by
DeLaCruz Systems. It includes everything listed under v1.7 below.

### New

- **R.A.D.I.O. plays `https://` streams**, and follows redirects and playlist entries
  between `http://` and `https://`. The server's certificate isn't checked.
- **R.A.D.I.O. has no station limit.** `/ERIC/RADIO.CFG` can list as many stations as
  memory allows (it was 24). LEFT/RIGHT move through the list a screen at a time.
- **G.A.M.E. saves while you play.** Battery saves are written to the SD card about two
  seconds after the game saves, not only on exit. An interrupted write keeps the
  previous save.
- **Time zone and 12/24-hour clock** can be chosen on the settings page, from 25 places
  with daylight saving handled. A zone typed into `/ERIC/CLOCK.CFG` by hand still works.
- **Update check.** S.Y.S.T.E.M. shows the firmware version, and pressing **U** checks
  GitHub for a newer release. Nothing is downloaded.

### Changed

- The start-up and S.Y.S.T.E.M. screens credit Morrolan.
- Licensing is corrected. The compiled firmware includes GPL libraries, so the UF2 is
  under the GPL-3.0. The ericOS source stays MIT. `THIRD_PARTY_NOTICES.md` lists every
  library, and each release has its source attached.
- The v1.6 and v1.7 UF2 files are no longer in `firmware/`.

### Known issues

- AAC, Ogg, FLAC, Opus and HLS radio streams aren't supported.
- W.E.B. opens `http://` pages only.
- The idle crash listed under v1.7 hasn't been seen since early builds, including a
  16-hour idle run.
- Not yet confirmed on hardware: `https://` radio, saving during a game, the time zone
  list, the update check, the rolling scanline, the low-battery warning, and G.A.M.E. in
  the new screen colours and scanlines.

## v1.7

Firmware: `ericOS-v1.7.uf2`, SHA-256
`da7eadfe57d502e16b4463dddb6e728bd50cf846237d51e9197126ed5fba9271`.

Everything new keeps its settings in plain text files under `/ERIC/` on the SD card.
Each file is created with defaults the first time it's needed, so it can be found in
**F.I.L.E.S.** and edited.

### Settings (S.Y.S.T.E.M. → ENTER)

A new settings page. LEFT/RIGHT changes a value and applies it straight away. Leaving
the page by any route saves to `/ERIC/SETTINGS.CFG`. The page scrolls, with `^` and `v`
at the right edge when there are more rows.

| Setting | Choices | Key in `SETTINGS.CFG` |
|---|---|---|
| Screen brightness | 1–8 | `BRIGHTNESS=` |
| Keyboard light | off, 1–4 | `KEYLIGHT=` |
| Volume (S.O.U.N.D., R.A.D.I.O., T.R.A.C.K.S. and system sounds) | 0–10 | `VOLUME=` |
| Dim screen after | never, 1, 2, 5, 10 or 30 minutes | `DIM=` |
| Screen colour | GREEN, AMBER, WHITE, CYAN | `COLOUR=` (or `COLOR=`) |
| CRT scanlines | OFF, FAINT, LIGHT, HEAVY | `SCANLINES=` |
| Rolling scanline | on/off | `ROLLSCAN=` |
| Start-up sound | on/off | `BOOTSOUND=` |
| Key clicks | on/off | `KEYCLICK=` |

The page also shows the battery level and which keyboard-controller firmware was
detected.

- **Screen colour.** Copies the phosphor of an old monochrome monitor: green (the
  original look), amber, white or cyan. Every colour on screen is a brightness of the
  chosen phosphor, including the Game Boy palette. T.R.A.C.K.S. keeps its own colours.
- **CRT scanlines.** Every other screen row is drawn darker: about 80% brightness for
  FAINT, 60% for LIGHT and 30% for HEAVY. They apply to every screen and the Game Boy
  picture, but not to photos in the image viewer.
- **Rolling scanline.** A faint bright band sweeps down the screen every few seconds,
  like the refresh bar on a filmed CRT. There isn't room for a copy of the screen in
  memory, so it reads the rows under the band back from the display and restores them
  as it moves. At start-up ericOS checks that the display can do this. If it can't, the
  settings row shows `DISPLAY CAN'T READ` and the band stays off. It pauses in G.A.M.E.
  and while the screen is dimmed.
- **Screen dimming.** After the chosen idle time the backlight drops to its lowest
  step. The next key press only wakes the screen and does nothing else. It never dims
  during a game.
- **Start-up sound and key clicks.** A short rising three-note beep while the boot
  screen shows, and a single tick on each key press except in a running game. Both
  follow the volume, and stay quiet while S.O.U.N.D., R.A.D.I.O. or T.R.A.C.K.S. are
  playing.
- **Keyboard-controller firmware.** ericOS detects the PicoCalc keyboard-controller
  firmware and only uses what it supports. The keyboard light, battery and dimming need
  the April 2025 or later firmware. On the original March 2025 firmware the settings
  page asks for an update, and keys, screen brightness and volume keep working.
  Backlight changes are retried and confirmed, and the page shows what the controller
  reported.

### Status bar

- **Clock.** Shows the time once Wi-Fi has synced it (NTP). The time zone is set in
  `/ERIC/CLOCK.CFG` as a POSIX `TZ=` string, with examples in the file. `24H=0`
  switches to 12-hour time. It isn't shown on T.R.A.C.K.S. or in a game.
- **Battery.** Level icon, with a lightning bolt while charging.
- **SD card icon.** Filled when a card is mounted, an outline when the slot is empty or
  the mount failed.
- **Low-battery warning.** At 10% or less while not charging, a warning replaces the
  footer for a few seconds and wakes a dimmed screen. It shows once, then again only
  after charging or once the level is back above 15%.

### SD card

- Cards inserted or swapped while running are detected and mounted, with no reboot
  needed.
- The mount is retried at power-on, when the card can miss the first attempt.
- Settings, Wi-Fi networks, the scratchpad note and the boot log all load when a card
  is mounted after boot.

### W.I.F.I.

- **Saved networks.** `/ERIC/WIFI.CFG` holds up to four networks as `SSID=` /
  `PASSWORD=` pairs, most preferred first. At boot they're tried in order behind the
  boot screen. Saved networks are marked `+` in the list and join without asking for
  the password. A password typed by hand is saved once the join succeeds.
- **Hotspot details.** The phone-transfer hotspot reads its name and password from
  `/ERIC/HOTSPOT.CFG`. Invalid values fall back to the defaults, and the transfer
  screen shows the values in use.

### R.A.D.I.O.

- **20 built-in stations**, up from four.
- **Stations from the SD card.** Stations come from `/ERIC/RADIO.CFG` (up to 24).
  Lines that can't be used are skipped with a note.
- **Playlists and redirects.** `.pls` and `.m3u` links are resolved, trying each
  stream they list in turn. HTTP redirects are followed, up to four. AAC, Ogg, FLAC,
  Opus, HLS and https-only streams are refused with a message that says why.
- **Now playing.** The current song title is shown when the station sends one. Accents
  are folded to plain letters.
- **Last station.** R.A.D.I.O. opens on the last station played, saved in
  `/ERIC/LASTSTN.CFG`. It's selected but doesn't start playing until you press ENTER.

### S.T.O.R.M.

- Press **U** on the forecast to switch between °F with mph and °C with km/h. The
  choice is saved as `UNITS=` in `/ERIC/WEATHER.CFG`.
- The seven-day forecast cards no longer overlap the "NEXT 7 DAYS" label.

### W.E.B.

- The text browser is now on the home screen. It was in the firmware before, but
  nothing opened it.
- UP/DOWN scroll a line and LEFT/RIGHT a screen. Blank lines left behind by HTML are
  collapsed, `host:port` addresses work, and the browser says plainly when an address
  is `https://` or Wi-Fi isn't connected.
- Fixed line breaks and text layout. Previously every character was drawn in the same
  place.

### G.A.M.E.

- The game list scrolls past eight entries, with a counter showing the position in the
  folder.
- The picture follows the screen colour and the CRT scanline setting.

### Diagnostics

- `/ERIC/BOOT.LOG` records the reset reason on every boot. After a watchdog or software
  reset it also records the previous run's uptime, open app and free memory.
- `/ERIC/HEARTBT.LOG` gets uptime, app and free memory every minute. It's rotated at
  64 KB.
- `WATCHDOG=1` in `/ERIC/DIAG.CFG` turns on a 16-second hardware watchdog, so a freeze
  reboots the device and gets logged. It's off by default.
- S.Y.S.T.E.M. shows the last reset reason, uptime and free memory.

### Building

- `build.sh` works on macOS.
- Library versions are pinned (GFX Library for Arduino 1.6.9, BackgroundAudio 1.4.4,
  TJpg_Decoder 1.1.0), and the build instructions are corrected.
- GitHub Actions builds and checks the UF2 on every pull request and push to `main`.
  Pushing a `v*` tag attaches the UF2 to that tag's release.
- `verify_uf2.py --markdown` prints the README's release table.
- The sketch is renamed to `EricOS.ino` so `arduino-cli` can find it. Unused old code
  was removed from `main.cpp`.

### Known issues

- The device can crash after being left idle for a long time. The diagnostics above
  were added to track this down. It isn't fixed yet.
- Not yet confirmed on hardware: the rolling scanline (it depends on the display
  reading pixels back), the key clicks after their last fix, the low-battery warning,
  and G.A.M.E. in the new screen colours and scanlines.
- R.A.D.I.O. and W.E.B. use plain HTTP only.

## v1.6

The original verified release: S.O.U.N.D., R.A.D.I.O., F.I.L.E.S., G.A.M.E.,
S.T.O.R.M., T.R.A.C.K.S., image viewing, A.D.D. and phone file transfer, all confirmed
on hardware.
