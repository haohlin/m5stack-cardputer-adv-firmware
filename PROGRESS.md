# Firmware-suite progress

## Completed

- Repository renamed to `m5stack-cardputer-adv-firmware` and made public.
- RFID2 and Claude Buddy histories joined in one Git graph.
- Both apps moved into independent `apps/<app>/` PlatformIO workspaces.
- Shared `./cardputer` build, release, stage, and debug entrypoint added.
- Launcher 8 MB OTA partition contract pinned and compiled by both apps.
- Direct Buddy serial flash moved to recovery-only tooling.
- Global Codex skill added for this firmware collection.
- Claude Buddy v1.3.0 recovered and tagged as historical raw-source provenance;
  it remains outside the Launcher release line.
- Claude Buddy app and raw Launcher OTA package provenance advanced to v1.4.0;
  its release tag remains blocked on physical Launcher-installed proof.
- Current Buddy build, install, and debug documentation exposes Launcher-only
  normal workflow; direct flash and erase remain recovery-only.
- Orca Cardputer Buddy now has independent firmware, Launcher-compatible root
  tooling, CA-validated WSS desktop bridge, protected USB pairing, bounded
  status protocol, and experimental Orca Desktop development plugin source.
  User-reviewed plugin commands explicitly bootstrap/start/status/stop bridge
  and run protected USB pairing; no separate companion UI exists. No command
  runs at install/enable; device and hardware proof remain operator actions.
- Orca Buddy v0.1.8 retains saved Wi-Fi credentials and directly reconnects to
  a reachable saved SSID without scanning or password entry. **Del** cancels a
  connection; **Ctrl + [** is Escape on Cardputer. Cancelling a saved-network
  retry retains credentials but pauses retry until a later successful/manual
  connection. Firmware, development plugin, bridge package, and MCP metadata
  share one visible version; build rejects a mismatch.
- Orca Buddy v0.1.8 pairing diagnosis now distinguishes no USB serial port from
  multiple ports, writes a protected secret-free plugin event log, and reports
  failed launchd jobs instead of calling them running. LaunchAgent runs Node
  explicitly and inherits the desktop PATH needed to find the official `orca`
  executable. Explicit Enable Bridge replaces a stale LAN endpoint and records
  that a fresh USB pairing is required.
- Claude Buddy BLE, character transfer/parser, transfer failure cleanup, status
  formatting, and host character tools hardened with focused regression coverage.
- RFID2 serial card writes, arm timeout, persisted input bounds, and Launcher
  staging hardened with focused regression coverage.
- Codex Security standard scan `804e44c6-b026-4ffe-bc91-3a04c568e42d` sealed
  bridge transport/auth, hook input bounds, character/archive availability,
  debug-content, and RFID serial confirmation findings. Source remediation
  requires CA-validated WSS, atomic bridge config replacement, local protected
  hook credential, transactional character staging, bounded ZIP extraction,
  exact confirmation, and matching physical UI arm for serial write/clone.
- Task 7b review remediation now requires CSPRNG-shaped bridge credentials,
  stores complete bridge state in one crash-atomic NVS record, binds serial
  write/clone to the armed card identity, and bounds loopback hook listener
  timeouts, connections, and requests per socket.
- Task 7b review follow-up makes the desktop bridge the sole credential
  generator, rotates unmarked legacy credentials once, rejects caller token
  environment variables and high-signal placeholder patterns, and reports
  bridge forget success only after persistent removal.
- Post-remediation Codex Security scan
  `b6a97a3f-2233-4fd6-ba4a-a2cc805cd8ee` found remaining source boundaries.
  Task 7c closes them with MCP bearer removal, owner-only Unix hook socket,
  bounded TLS/WebSocket/device state, credential-free Buddy artifacts, recursive
  debug redaction, all-app contained Launcher staging, semantic character
  validation/resource limits, RFID physical-key arm origin, and exact local-state
  serial confirmations.
- Task 7c review follow-up separates exact-confirm validity from its possibly
  empty command body, restoring documented key/reset/selected-slot clear forms,
  and makes protected pairing CLI output prevalidated, failure-clean, and usable
  when its local `release` parent does not yet exist. Follow-up review also
  proves exact modes under restrictive umask and changes final publication to
  exclusive directory reservation, so raced empty-directory/symlink targets
  are refused rather than replaced.
- RFID2 v1.6.0 simplifies the on-device workflow from three modes to two
  (`READ` and unified smart `WRITE`): `WRITE` verifies all 47 data blocks,
  automatically rewrites Block 0/UID on magic cards (Gen2/CUID first, clean
  Gen1a fallback) while reporting fixed-UID cards (e.g. M5Stack F08) cleanly
  as `Data written` without a false failure, removes two-row focus switching
  (Up/Down toggles mode, Left/Right selects slot), adds an armed countdown and
  same-UID warning, auto-advances the boot splash, and keeps `clone` as a
  serial alias under the same physical-arm guard.

## Latest verification

- RFID2 v1.6.0 Launcher-OTA build (620,672 B, Flash 620,301 B / 12.0%, RAM
  28,544 B / 8.7%, commit `aad34c6ffd5a`) passed 7/7 RFID2 security + protocol
  ASan/UBSan tests and root Cardputer tool checks, was staged via Launcher USB
  MSC, installed on physical Cardputer ADV, and verified live over `/dev/cu.usbmodem2101`:
  - Boot, version (`1.6.0`), I2C `0x28` (`rfid_ver=0x15`), microSD persistence,
    and 64/64-block reads of both `73 30 7B 52` (Slot 1) and `D7 07 ED 56` (Slot 2) passed.
  - Full unified WRITE of Slot 1 (`73 30 7B 52`) onto Gen2/CUID magic card
    `D7 07 ED 56` succeeded end-to-end: `result=ok`, `post_uid="73 30 7B 52"`,
    `uid_status="copied_gen2"`, `uid_verified=true`, `block0_verify="verified"`,
    `gen2_status=1`, `gen1a_stage="not_tried"`, `blocks_written=48`,
    `write_failures=0`.
- RFID2 v1.5.11 verified live on physical Cardputer ADV + Unit RFID2 (I2C
  `0x28`, `rfid_ver=0x15`, `sd_ready=true`): 64-block read dropped from 11.34s
  (v1.5.9) to 1.71s; `probe` and `verify` confirmed 47/47 data blocks written
  cleanly to M5Stack F08 card `C3 17 43 05` while wire telemetry (`gen2_status=9`
  NACK, `gen1a_status=4` timeout) confirmed F08 fixed-UID hardware limit.
- RFID2 Task 7c Launcher-OTA build: 611,552 bytes.
- Claude Buddy Task 7c Launcher-OTA build: 1,818,544 bytes.
- Both fit Launcher `ota_0` limit: 5,177,344 bytes.
- Root tool checks and focused RFID2 and Claude Buddy host security tests passed.
- Historical v1.3.0 source build passed; its clean-build hash differs from the
  observed binary as accepted floating-dependency drift.
- Security regressions cover unauthenticated/oversized hook rejection,
  sanitized health, configured/generated token rules, hook admission limits,
  secure pairing, atomic bridge-record integrity, bridge transfer rejection,
  character rollback, ZIP limits, and RFID arm identity matching.
- Task 7c executable regressions cover Unix socket ownership/non-socket refusal,
  MCP tool surface, fixed-base upgrades, bounded device/relay data, nested
  `hookToken` redaction, root staging symlink attacks, character source/output
  limits and semantic rollback, RFID arm origin, and exact confirm parsing.
- Task 7c review regressions execute empty-body exact-confirm positive/negative
  parsing plus real pairing CLI success, protected modes, exclusive retry, and
  precondition-failure cleanup.
- Orca Buddy host core, desktop bridge, root contract, and plugin package checks
  pass. Firmware/package staging and physical Launcher/device proof remain
  separate pending operator action.
- Orca Buddy v0.1.8 replaces custom Wi-Fi/pairing blobs. Wi-Fi uses Environment
  Monitor's direct long-lived `Preferences` string-key path; pairing uses fixed
  192-byte NVS chunks rather than a rejected 1,340-byte contiguous record or
  shared SPIFFS. It deletes legacy records on first boot. USB CDC port selection waits through a bounded
  macOS re-enumeration gap before pairing. Host core (12 groups), version
  contract (3), serial sender/port selection/status parser (8), plugin (16),
  bridge (28), and Launcher build (1,074,933 bytes) pass. Device Diagnostics
  presents only fixed secret-free Wi-Fi/pairing/WSS state to isolate live
  failures. Current v0.1.8 artifact still needs Launcher installation, Wi-Fi
  save/reboot proof, USB pairing, then WSS bridge proof.

## Pending hardware proof

- RFID2 v1.6.0: Gen1a backdoor live card proof (Gen2/CUID 48/48 write + UID
  verification and M5Stack F08 47/47 fixed-UID write already verified on hardware).
- Install Claude Buddy v1.4.0 through Launcher on physical Cardputer ADV.
- Claude Buddy: boot, USB serial, BLE advertising/pairing, permission prompt.
- Orca Buddy: install current v0.1.8 artifact through Launcher, then pair through
  Orca Command Palette while a USB **data** serial port is present. Wi-Fi only
  carries runtime WSS after pairing. Confirm WSS connected state and public Orca
  worktree summary over Wi-Fi.

## External security residuals

- Source validation cannot prove deployed ESP32 secure boot, flash encryption,
  or NVS encryption. Enabling them is a separate irreversible provisioning
  decision; no eFuse changes occur here.
- RFID2 microSD dump/key contents and host physical USB are owner-operated lab
  data. This release documents but does not claim encrypted removable storage.
- Physical Wi-Fi bridge needs operator-provided TLS certificate/private key/
  public CA and device smoke proof. Private key must remain outside repository.
- Task 7c evidence is source/host/build only. It does not prove physical Launcher
  install, runtime TLS on device, secure boot, flash encryption, NVS encryption,
  or eFuse state; no device or irreversible action occurred.
