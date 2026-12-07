#include "utf8.h"

size_t utf8Decode(const unsigned char* bytes, size_t len, uint32_t* outCp) {
  if (len == 0) return 0;
  unsigned char b0 = bytes[0];
  if (b0 < 0x80) {
    *outCp = b0;
    return 1;
  }

  size_t need = 0;
  uint32_t cp = 0;
  uint32_t minCp = 0;
  if ((b0 & 0xE0) == 0xC0) {
    need = 2;
    cp = b0 & 0x1Fu;
    minCp = 0x80;
  } else if ((b0 & 0xF0) == 0xE0) {
    need = 3;
    cp = b0 & 0x0Fu;
    minCp = 0x800;
  } else if ((b0 & 0xF8) == 0xF0) {
    need = 4;
    cp = b0 & 0x07u;
    minCp = 0x10000;
  } else {
    return 0;
  }

  if (len < need) return 0;
  for (size_t i = 1; i < need; i++) {
    if ((bytes[i] & 0xC0) != 0x80) return 0;
    cp = (cp << 6) | (bytes[i] & 0x3Fu);
  }
  if (cp < minCp || cp > 0x10FFFFu || (cp >= 0xD800u && cp <= 0xDFFFu)) {
    return 0;
  }
  *outCp = cp;
  return need;
}

size_t utf8CodepointWidth(uint32_t cp) {
  if ((cp >= 0x0300u && cp <= 0x036Fu) ||
      (cp >= 0x200Bu && cp <= 0x200Du) || cp == 0xFEFFu) {
    return 0;
  }
  if ((cp >= 0x1100u && cp <= 0x115Fu) ||
      (cp >= 0x2E80u && cp <= 0x9FFFu && cp != 0x303Fu) ||
      (cp >= 0xAC00u && cp <= 0xD7A3u) ||
      (cp >= 0xF900u && cp <= 0xFAFFu) ||
      (cp >= 0xFE10u && cp <= 0xFE19u) ||
      (cp >= 0xFE30u && cp <= 0xFE6Fu) ||
      (cp >= 0xFF01u && cp <= 0xFF60u) ||
      (cp >= 0xFFE0u && cp <= 0xFFE6u) ||
      (cp >= 0x1F300u && cp <= 0x1FAFFu) ||
      (cp >= 0x20000u && cp <= 0x3FFFDu)) {
    return 2;
  }
  return 1;
}
