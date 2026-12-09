#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

constexpr uint8_t RFID_CLASSIC_1K_BLOCKS = 64;
constexpr uint8_t RFID_CLASSIC_1K_SECTORS = 16;
constexpr uint8_t RFID_CLASSIC_BLOCK_SIZE = 16;
constexpr uint8_t RFID_CLASSIC_KEY_SIZE = 6;

// MIFARE Classic 1K compatible SAK values:
// - 0x08: NXP MIFARE Classic 1K (4-byte and 7-byte EV1)
// - 0x28: SmartMX / JCOP / dual-interface with MIFARE Classic 1K emulation
// - 0x88: Infineon MIFARE Classic 1K
inline bool rfidIsClassic1kCompatibleSak(uint8_t sak) {
  return sak == 0x08 || sak == 0x28 || sak == 0x88;
}

// Validates the MIFARE Classic sector-trailer access-bit complement encoding
// (NXP MF1S50YYX datasheet §8.7.1). A format violation irreversibly locks the
// entire sector on genuine silicon.
inline bool rfidAccessBitsValid(uint8_t b6, uint8_t b7, uint8_t b8) {
  const uint8_t c1Inv = b6 & 0x0F;
  const uint8_t c2Inv = (b6 >> 4) & 0x0F;
  const uint8_t c3Inv = b7 & 0x0F;
  const uint8_t c1 = (b7 >> 4) & 0x0F;
  const uint8_t c2 = b8 & 0x0F;
  const uint8_t c3 = (b8 >> 4) & 0x0F;
  return ((c1 ^ c1Inv) == 0x0F) && ((c2 ^ c2Inv) == 0x0F) && ((c3 ^ c3Inv) == 0x0F);
}

// Decodes the sector trailer (block 3) access bits [C1 C2 C3] as 0..7,
// or returns 0xFF if the complement encoding is invalid.
inline uint8_t rfidTrailerAccessGroup(uint8_t b6, uint8_t b7, uint8_t b8) {
  if (!rfidAccessBitsValid(b6, b7, b8)) return 0xFF;
  const uint8_t c1 = (b7 >> 4) & 0x0F;
  const uint8_t c2 = b8 & 0x0F;
  const uint8_t c3 = (b8 >> 4) & 0x0F;
  return (uint8_t)(((c1 & 8) >> 1) | ((c2 & 8) >> 2) | ((c3 & 8) >> 3));
}

// Returns true iff MIFARE Classic hardware returns Key B verbatim on a trailer
// read (access groups 000, 001, 010). For all other groups (011..111), Key B
// reads back as all zeroes regardless of its stored value.
inline bool rfidTrailerKeyBReadable(uint8_t b6, uint8_t b7, uint8_t b8) {
  const uint8_t g3 = rfidTrailerAccessGroup(b6, b7, b8);
  return g3 <= 2;
}

// Returns true iff the 4-byte UID block 0 is safe to write onto a 4-byte magic
// (Gen2/CUID or Gen1a) Classic 1K card without bricking anticollision:
// - source UID must be 4 bytes (7-byte dumps have no BCC at byte 4)
// - byte 4 must equal XOR(bytes 0..3) (BCC)
// - byte 5 (SAK) must be Classic 1K compatible
// - bytes 6..7 (ATQA) must be non-zero
inline bool rfidBlock0ValidFor4ByteClone(const uint8_t block0[RFID_CLASSIC_BLOCK_SIZE],
                                         uint8_t sourceUidSize) {
  if (!block0 || sourceUidSize != 4) return false;
  const uint8_t bcc = (uint8_t)(block0[0] ^ block0[1] ^ block0[2] ^ block0[3]);
  if (block0[4] != bcc) return false;
  if (!rfidIsClassic1kCompatibleSak(block0[5])) return false;
  if ((block0[6] | block0[7]) == 0) return false;
  return true;
}

// Checks whether a selected card's UID bytes match the UID recorded in block 0.
inline bool rfidUidBytesMatchBlock0(const uint8_t* uidBytes, uint8_t uidSize,
                                    const uint8_t block0[RFID_CLASSIC_BLOCK_SIZE]) {
  if (!uidBytes || !block0) return false;
  if (uidSize == 4) {
    const uint8_t bcc = (uint8_t)(uidBytes[0] ^ uidBytes[1] ^ uidBytes[2] ^ uidBytes[3]);
    return memcmp(uidBytes, block0, 4) == 0 && block0[4] == bcc;
  }
  if (uidSize == 7) {
    return memcmp(uidBytes, block0, 7) == 0;
  }
  return false;
}

// Reconstructs a writable 16-byte sector trailer from the read trailer block
// and any keys recovered during authentication. Refuses malformed access bits
// or sectors with no known key so cloning never bricks a sector.
inline bool rfidBuildSafeTrailer(const uint8_t srcTrailer[RFID_CLASSIC_BLOCK_SIZE],
                                 const uint8_t keyA[RFID_CLASSIC_KEY_SIZE], bool keyAKnown,
                                 const uint8_t keyB[RFID_CLASSIC_KEY_SIZE], bool keyBKnown,
                                 uint8_t outTrailer[RFID_CLASSIC_BLOCK_SIZE]) {
  if (!srcTrailer || !outTrailer) return false;
  if (!rfidAccessBitsValid(srcTrailer[6], srcTrailer[7], srcTrailer[8])) return false;
  if (!keyAKnown && !keyBKnown) return false;

  const uint8_t* effectiveKeyA = keyAKnown ? keyA : keyB;
  memcpy(&outTrailer[0], effectiveKeyA, RFID_CLASSIC_KEY_SIZE);
  memcpy(&outTrailer[6], &srcTrailer[6], 4);
  if (keyBKnown) {
    memcpy(&outTrailer[10], keyB, RFID_CLASSIC_KEY_SIZE);
  } else if (rfidTrailerKeyBReadable(srcTrailer[6], srcTrailer[7], srcTrailer[8])) {
    memcpy(&outTrailer[10], &srcTrailer[10], RFID_CLASSIC_KEY_SIZE);
  } else {
    memcpy(&outTrailer[10], effectiveKeyA, RFID_CLASSIC_KEY_SIZE);
  }
  return true;
}

// Counts space-separated hex byte tokens in a formatted UID string ("73 30 7B 52" -> 4).
inline uint8_t rfidInferUidSizeFromString(const char* uidStr) {
  if (!uidStr || !uidStr[0]) return 0;
  uint8_t count = 0;
  bool inToken = false;
  for (const char* p = uidStr; *p; ++p) {
    const bool isSpace = (*p == ' ' || *p == '\t' || *p == ':' || *p == '-');
    if (!isSpace && !inToken) {
      count++;
      inToken = true;
    } else if (isSpace) {
      inToken = false;
    }
  }
  return count;
}
