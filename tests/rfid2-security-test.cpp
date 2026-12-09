#include <assert.h>
#include <stdint.h>
#include <string.h>

#include "security_utils.h"
#include "rfid_protocol.h"

int main() {
  const char* confirmed = "write-block 4 00112233445566778899aabbccddeeff confirm";
  size_t bodyLength = 0;
  assert(rfidConfirmedCommandLength(confirmed, &bodyLength));
  assert(bodyLength == strlen("write-block 4 00112233445566778899aabbccddeeff"));
  assert(strncmp(confirmed, "write-block 4 00112233445566778899aabbccddeeff", bodyLength) == 0);
  assert(rfidConfirmedCommandLength("confirm", &bodyLength));
  assert(bodyLength == 0);
  assert(rfidConfirmedCommandLength("confirm  ", &bodyLength));
  assert(bodyLength == 0);
  assert(rfidConfirmedCommandLength("all confirm", &bodyLength));
  assert(bodyLength == strlen("all"));
  assert(rfidConfirmedCommandLength("1 confirm", &bodyLength));
  assert(bodyLength == strlen("1"));
  assert(!rfidConfirmedCommandLength(nullptr, &bodyLength));
  assert(!rfidConfirmedCommandLength("", &bodyLength));
  assert(!rfidConfirmedCommandLength("write-block 4 00", &bodyLength));
  assert(!rfidConfirmedCommandLength("write-block 4 00 confirmation", &bodyLength));
  assert(!rfidConfirmedCommandLength("write-block 4 00 xconfirm", &bodyLength));
  assert(!rfidConfirmedCommandLength("write 1 confirmation", &bodyLength));
  assert(!rfidConfirmedCommandLength("write 1 xconfirm", &bodyLength));
  assert(!rfidConfirmedCommandLength("confirm extra", &bodyLength));
  assert(!rfidConfirmedCommandLength("xconfirm", &bodyLength));

  const uint32_t started = 1000;
  const uint32_t deadline = rfidWriteArmDeadline(started);
  assert(rfidArmStillValid(started + 7999, deadline));
  assert(!rfidArmStillValid(started + 8000, deadline));
  assert(!rfidArmStillValid(started + 9000, deadline));
  const uint32_t wrappedStart = UINT32_MAX - 4000;
  const uint32_t wrappedDeadline = rfidWriteArmDeadline(wrappedStart);
  assert(rfidArmStillValid(wrappedStart + 1, wrappedDeadline));
  assert(!rfidArmStillValid(wrappedDeadline, wrappedDeadline));
  assert(rfidSerialDestructiveArmValid(started + 7999, deadline, RfidArmOrigin::PhysicalKeyboard, true, true, "04 AA BB CC", "04 AA BB CC"));
  assert(!rfidSerialDestructiveArmValid(started + 7999, deadline, RfidArmOrigin::AutoCard, true, true, "04 AA BB CC", "04 AA BB CC"));
  assert(!rfidSerialDestructiveArmValid(started + 7999, deadline, RfidArmOrigin::None, true, true, "04 AA BB CC", "04 AA BB CC"));
  assert(!rfidSerialDestructiveArmValid(started + 7999, deadline, RfidArmOrigin::PhysicalKeyboard, false, true, "04 AA BB CC", "04 AA BB CC"));
  assert(!rfidSerialDestructiveArmValid(started + 7999, deadline, RfidArmOrigin::PhysicalKeyboard, true, false, "04 AA BB CC", "04 AA BB CC"));
  assert(!rfidSerialDestructiveArmValid(started + 7999, deadline, RfidArmOrigin::PhysicalKeyboard, true, true, "04 AA BB CC", "04 11 22 33"));
  assert(!rfidSerialDestructiveArmValid(started + 7999, deadline, RfidArmOrigin::PhysicalKeyboard, true, true, "", "04 AA BB CC"));

  assert(rfidPersistFileAllowed(4096, RFID_MAX_SLOT_FILE_BYTES));
  assert(!rfidPersistFileAllowed(RFID_MAX_SLOT_FILE_BYTES + 1, RFID_MAX_SLOT_FILE_BYTES));
  assert(rfidPersistLineAllowed(RFID_MAX_PERSIST_LINE_CHARS));
  assert(!rfidPersistLineAllowed(RFID_MAX_PERSIST_LINE_CHARS + 1));
  assert(rfidKeyCountAllowsInsert(RFID_MAX_MIFARE_KEYS - 1));
  assert(!rfidKeyCountAllowsInsert(RFID_MAX_MIFARE_KEYS));

  // SAK compatibility (standard 1K, SmartMX/dual-interface 1K, Infineon 1K)
  assert(rfidIsClassic1kCompatibleSak(0x08));
  assert(rfidIsClassic1kCompatibleSak(0x28));
  assert(rfidIsClassic1kCompatibleSak(0x88));
  assert(!rfidIsClassic1kCompatibleSak(0x00));  // Ultralight/NTAG
  assert(!rfidIsClassic1kCompatibleSak(0x09));  // Mini
  assert(!rfidIsClassic1kCompatibleSak(0x18));  // 4K
  assert(!rfidIsClassic1kCompatibleSak(0x20));  // ISO14443-4 / DESFire
  assert(!rfidIsClassic1kCompatibleSak(0x04));  // Incomplete UID

  // Access-bit complement validation & trailer Key B readability
  assert(rfidAccessBitsValid(0xFF, 0x07, 0x80));  // Factory transport (g3 = 001)
  assert(rfidTrailerAccessGroup(0xFF, 0x07, 0x80) == 1);
  assert(rfidTrailerKeyBReadable(0xFF, 0x07, 0x80));

  assert(rfidAccessBitsValid(0x78, 0x77, 0x88));  // MAD (g3 = 011, Key B unreadable)
  assert(rfidTrailerAccessGroup(0x78, 0x77, 0x88) == 3);
  assert(!rfidTrailerKeyBReadable(0x78, 0x77, 0x88));

  assert(rfidAccessBitsValid(0x08, 0x77, 0x8F));  // Key B write-only (g3 = 011)
  assert(!rfidTrailerKeyBReadable(0x08, 0x77, 0x8F));

  assert(rfidAccessBitsValid(0x7F, 0x07, 0x88));  // Read-only data Key A, Key B writes (g3 = 011)
  assert(!rfidTrailerKeyBReadable(0x7F, 0x07, 0x88));

  assert(!rfidAccessBitsValid(0x00, 0x00, 0x00));  // Corrupt complement bits
  assert(!rfidAccessBitsValid(0xFF, 0x07, 0x81));  // Single-bit flip -> must reject
  assert(rfidTrailerAccessGroup(0x00, 0x00, 0x00) == 0xFF);
  assert(!rfidTrailerKeyBReadable(0x00, 0x00, 0x00));

  // Block 0 validation for 4-byte magic card clone (BCC + SAK + ATQA)
  const uint8_t validBlock0[16] = {0x73, 0x30, 0x7B, 0x52, 0x6A, 0x08, 0x04, 0x00,
                                   0x03, 0x5D, 0x0B, 0x78, 0x03, 0xC4, 0x23, 0x90};
  assert(rfidBlock0ValidFor4ByteClone(validBlock0, 4));
  assert(!rfidBlock0ValidFor4ByteClone(validBlock0, 7));  // 7-byte UID must never write to 4-byte magic card
  assert(!rfidBlock0ValidFor4ByteClone(validBlock0, 0));

  uint8_t badBcc[16];
  memcpy(badBcc, validBlock0, 16);
  badBcc[4] ^= 0x01;
  assert(!rfidBlock0ValidFor4ByteClone(badBcc, 4));

  uint8_t badSak[16];
  memcpy(badSak, validBlock0, 16);
  badSak[5] = 0x00;  // Ultralight SAK
  assert(!rfidBlock0ValidFor4ByteClone(badSak, 4));

  uint8_t zeroAtqa[16];
  memcpy(zeroAtqa, validBlock0, 16);
  zeroAtqa[6] = 0x00;
  zeroAtqa[7] = 0x00;
  assert(!rfidBlock0ValidFor4ByteClone(zeroAtqa, 4));

  // UID vs Block 0 matching
  const uint8_t uid4[4] = {0x73, 0x30, 0x7B, 0x52};
  assert(rfidUidBytesMatchBlock0(uid4, 4, validBlock0));
  assert(!rfidUidBytesMatchBlock0(uid4, 4, badBcc));

  // Safe trailer reconstruction
  const uint8_t keyA[6] = {0xA0, 0xA1, 0xA2, 0xA3, 0xA4, 0xA5};
  const uint8_t keyB[6] = {0xB0, 0xB1, 0xB2, 0xB3, 0xB4, 0xB5};
  const uint8_t zeroKey[6] = {0, 0, 0, 0, 0, 0};
  uint8_t outTrailer[16] = {};

  // 1) Transport trailer with readable all-zero Key B must preserve 000000000000
  const uint8_t transportZeroKeyB[16] = {0, 0, 0, 0, 0, 0, 0xFF, 0x07, 0x80, 0x69, 0, 0, 0, 0, 0, 0};
  assert(rfidBuildSafeTrailer(transportZeroKeyB, keyA, true, zeroKey, false, outTrailer));
  assert(memcmp(&outTrailer[0], keyA, 6) == 0);
  assert(memcmp(&outTrailer[6], &transportZeroKeyB[6], 4) == 0);
  assert(memcmp(&outTrailer[10], zeroKey, 6) == 0);

  // 2) MAD trailer with known Key B uses recovered Key B instead of overwriting with Key A
  const uint8_t madTrailer[16] = {0, 0, 0, 0, 0, 0, 0x78, 0x77, 0x88, 0xC1, 0, 0, 0, 0, 0, 0};
  assert(rfidBuildSafeTrailer(madTrailer, keyA, true, keyB, true, outTrailer));
  assert(memcmp(&outTrailer[0], keyA, 6) == 0);
  assert(memcmp(&outTrailer[10], keyB, 6) == 0);

  // 3) MAD trailer with unknown Key B falls back to Key A
  assert(rfidBuildSafeTrailer(madTrailer, keyA, true, zeroKey, false, outTrailer));
  assert(memcmp(&outTrailer[10], keyA, 6) == 0);

  // 4) Corrupt access bits must be rejected (never brick a sector)
  const uint8_t corruptTrailer[16] = {0, 0, 0, 0, 0, 0, 0xFF, 0x00, 0x80, 0x69, 0, 0, 0, 0, 0, 0};
  assert(!rfidBuildSafeTrailer(corruptTrailer, keyA, true, keyB, true, outTrailer));

  // 5) No known key at all must be rejected
  assert(!rfidBuildSafeTrailer(madTrailer, zeroKey, false, zeroKey, false, outTrailer));

  // UID string size inference
  assert(rfidInferUidSizeFromString("73 30 7B 52") == 4);
  assert(rfidInferUidSizeFromString("04 11 22 33 44 55 66") == 7);
  assert(rfidInferUidSizeFromString("") == 0);
  return 0;
}
