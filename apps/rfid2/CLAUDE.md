# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

Standalone PlatformIO/Arduino firmware for the **M5Stack Cardputer-Adv** (ESP32-S3)
driving a **Unit RFID2** (WS1850S / MFRC522-class, I2C `0x28` on the Grove port,
SDA=G2/SCL=G1). It is a keyboard-driven, slot-based MIFARE Classic 1K
reader / writer / cloner for the owner's own lab cards.

This is `apps/rfid2` inside M5Stack Cardputer ADV Firmware. Run collection
commands from repository root (`./cardputer build|release|stage rfid2`); keep
this app's PlatformIO environment and release version independent from other
apps. Legacy `v*` tags identify RFID2. New tags use `rfid2-vX.Y.Z`.

## Deploy flow — THE LAUNCHER ALWAYS STAYS ON THE DEVICE

**Never flash RFID2 (or any user firmware) directly via esptool.**
The `bmorcelli/Launcher` firmware lives permanently on the device. User firmwares
are `.bin` files placed on the SD card and installed via the launcher's OTA.

```
1. Enable USB MSC on device: launcher → Settings → USB MSC
2. From collection root run: ./cardputer stage rfid2
         (builds, validates, copies raw bin to SD tools/, ejects SD)
3. On device: exit USB MSC → navigate to tools/ → select bin → Install
4. Launcher OTA flashes it to ota_0. Hold any key at boot to return to launcher.
```

SD card layout: `tools/` (RFID2, Claude Buddy…), `games/`, `apps/`, `downloads/`

```sh
./cardputer stage rfid2                                # build + deploy to SD
./cardputer debug rfid2 serial /dev/cu.usbmodem2101    # serial monitor
./cardputer debug rfid2 status /dev/cu.usbmodem2101    # parsed status
./apps/rfid2/scripts/send_command.sh "<cmd>" /dev/cu.usbmodem2101
./cardputer build rfid2                                # build only
```

esptool is **only** used to restore the launcher if it is ever wiped:
`0x0 /tmp/launcher-bins/Launcher-m5stack-cardputer.bin`
- Serial command surface (115200): `status slots next ui mode read|write|clone
  slot <1-4> scan probe verify [slot] store [slot] [confirm] dump [slot] write [slot] confirm
  clone [slot] confirm write-block <block> <32hex> confirm (always rejected) keys key add|clear|reset
  trailers on|off sd clear [slot]|all confirm reset-rfid version help`.

## Architecture (the parts that span files / aren't obvious)

- **`src/main.cpp` is the entire firmware** — one translation unit, anonymous
  namespace. `platformio.ini` `build_src_filter` selects exactly one `.cpp` per
  env; `serial_probe.cpp`, `jtag_probe.cpp`, `jtag_min.cpp` are diagnostic-only
  builds (probe/jtag envs), never compiled into the RFID2 firmware.
- **Card selection uses WUPA, not REQA.** The 50 ms live preview poll
  (`pollCardPreview`) ends with `PICC_HaltA()`, so a card sits in HALT between
  polls. `wakeAndSelectCard()` uses `PICC_WakeupA` (+ retry) which wakes HALT and
  IDLE cards; `PICC_IsNewCardPresent()` (REQA) does **not** wake HALT and will
  intermittently fail. All explicit read/write/clone selection goes through
  `wakeAndSelectCard()`.
- **microSD must use the `FSPI` host.** The Cardputer-Adv **display owns
  `SPI3_HOST` (Arduino `HSPI`)** (M5GFX autodetect). The SD `SPIClass` is `FSPI`
  on SCK=40/MISO=39/MOSI=14/CS=12. Using `HSPI` for SD collides with the panel
  bus and makes `SD.begin()` fail. SD is purely additive: every SD access is
  guarded by `sdReady`, and all slots/keys work fully in RAM when no card is in.
  Verified on hardware: with a FAT32 card inserted + reset, `sd_ready=true` and
  slots/keys/config (`/rfid/slot*.dump`, `keys.txt`, `config.txt`) survive a
  power-cycle.
- **GPIO5 must be driven HIGH before SD init when the LoRa Cap is attached.**
  GPIO5 is the LoRa Cap's SPI CS and both it and the SD share the FSPI bus. If
  GPIO5 floats LOW at boot, the LoRa chip asserts on FSPI during `SD.begin()` →
  bus contention → `sd_ready=false`. Fix: `pinMode(5,OUTPUT); digitalWrite(5,HIGH)`
  in `setup()` before `initSdStorage()`. Same fix is in the M5Stack Launcher
  (boards/m5stack-cardputer/interface.cpp:84).
- **Slot model.** 4 `StoredDump` slots (RAM), each a full MIFARE 1K image with
  per-sector working Key A + Key B + readable mask. Persisted to `/rfid/slot*.dump`
  text files and reloaded on boot when SD is present; key dictionary persists to
  `/rfid/keys.txt`. On load, counts are recomputed from parsed data (don't trust
  the stored `counts` line).
- **Multi-key dictionary auth.** `authenticateSectorWithKeyType()` tries
  `FFFFFFFFFFFF` first, then last-working / stored slot priority keys, then the
  rest of `mifareKeys`, supporting both Key A and Key B (with Key B write
  fallback on NACK), verifying `Status2Reg` `MFCrypto1On`, and checking UID
  identity on every re-select. Seeded with public defaults in
  `seedDefaultKeyDictionary()`. Unknown-key sectors are simply reported failed
  (no Crypto1 cracking — see "Future / out of scope" below).
- **Navigation** is direct 1-step (no focus row): **Up/Down** (`;`/`.`), Space,
  or Tab toggle **READ ↔ WRITE**; **Left/Right** (`,`/`/`) select **Slot 1–4**.
  `R`/`W` (`C`) jump mode, `1-4` jump slot, Enter runs/confirms (or dismisses a
  success screen), Del clears, Esc/backtick cancels/home. **M** opens the options
  overlay (brightness, 5-level sound default off, trailer writes default off;
  Esc/Back/M closes, saved to `config.txt`). Boot plays a brief animated splash
  (~1.1 s) and enters the HUD automatically (any key skips early).
- **Two modes / actions** (UI tabs **READ** and **WRITE**):
  - READ = scans all 16 sectors into the selected slot (auto-reads empty slot;
    asks confirmation before overwriting an occupied slot).
  - WRITE = unified smart write: data blocks first with readback verification
    (Key A + Key B fallback), then block 0/UID (gen2/CUID direct write first,
    then clean `openGen1aBackdoor()` fallback, with BCC/SAK/ATQA safety guard
    and post-write verification; standard fixed-UID cards report `Data written`
    / `UID fixed (not magic)` with 0 errors), then sector trailers LAST when
    `cloneWriteTrailers` is enabled (off by default, with access-bit complement
    validation). `clone` remains a serial alias to unified `write`.
- **UI is a 240×135 TFT HUD** (`drawHome`) with a per-mode accent (green/amber/red).
  `drawLines` paints full-screen result/notice screens and sets
  `resultScreenActive` so the preview poll won't repaint over a result.

## Conventions / gotchas

- After editing code, the workspace asks to run `graphify update .` (AST-only) —
  it is often unavailable in-shell; note it rather than failing.
- Destructive RF ops (write/clone) are intentionally double-confirmed (arm →
  confirm within 8 s on device; `confirm` keyword over serial). Serial execution
  also reselects and matches the first card UID seen for that arm. Keep those
  guards; `write-block` stays serial-disabled.
- Bump `kFwVersion` in `src/main.cpp` for any behavioral change; it's reported by
  `version`/`status` and used to confirm the running build.

## Future / out of scope

Deliberately NOT implemented, with the technical reason each is infeasible on this
hardware/library stack (don't accept tickets to "just add" these without it):

- **Nested / hardnested key recovery (Crypto1 cracking).** Recovering unknown keys
  needs raw encrypted nonce capture and precise command timing from the PCD. The
  I2C MFRC522 lib exposes no raw nonce stream / low-level transceive timing, so
  cracking can't run on-device. Only dictionary auth is feasible; unknown-key
  sectors are reported failed.
- **Key copying (reading Key A/B back).** MIFARE Classic trailers never return the
  stored keys on a read — key bytes always read as zeros (only access bits are
  readable). A dump can't recover original secret keys; clones reuse the per-sector
  working Key A discovered during the read plus the dictionary.
- **DESFire / MIFARE Plus.** Not Classic/Crypto1 cards — they need a full ISO
  14443-4 (T=CL) APDU transport plus DES/3DES/AES secure messaging (and SL1/2/3 for
  Plus): an entirely separate command + crypto stack. Out of scope.
- **125 kHz cards.** The RFID2 (WS1850S) is a 13.56 MHz reader; 125 kHz needs
  different hardware.

## Repo rules

- Prefer fetching/building on mature, official, or well-maintained open-source
  solutions over reinventing functionality. For this project that means M5Stack's
  official libraries (M5Unified, M5Cardputer, M5GFX), library-provided example
  sketches, and established community projects — use those as the starting point
  instead of writing equivalent code from scratch.
- Pin the official M5 libraries as the project SDK: M5Unified, M5Cardputer (board
  support), and the M5Stack-recommended RFID2 driver (kkloesener/MFRC522_I2C) are
  pinned to exact versions/commits in `platformio.ini` for reproducible builds. Do
  not swap these for alternative forks without a clear, documented reason.
