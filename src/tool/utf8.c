#include "tool/utf8.h"

size_t utf8BomLength(const char* bytes, size_t len) {
  if (bytes == nullptr || len < UTF8_BOM_LEN) return 0;
  if ((unsigned char)bytes[0] == 0xEFu && (unsigned char)bytes[1] == 0xBBu &&
      (unsigned char)bytes[2] == 0xBFu) {
    return UTF8_BOM_LEN;
  }
  return 0;
}

size_t utf8Decode(const char* bytes, size_t len, uint32_t* outCp) {
  if (bytes == nullptr || len == 0) return 0;
  const unsigned char* p = (const unsigned char*)bytes;
  unsigned char b0 = p[0];
  // 1 字节 ASCII：0xxxxxxx（U+0000..U+007F）
  if (b0 < 0x80u) {
    if (outCp != nullptr) *outCp = b0;
    return 1;
  }

  // 按首字节前缀确定序列长度、首字节有效位，以及防过长编码的最小码点下界：
  //   2 字节：110xxxxx 10xxxxxx                   （U+0080..U+07FF）
  //   3 字节：1110xxxx 10xxxxxx 10xxxxxx          （U+0800..U+FFFF）
  //   4 字节：11110xxx 10xxxxxx 10xxxxxx 10xxxxxx （U+10000..U+10FFFF）
  size_t need = 0;
  uint32_t cp = 0;
  uint32_t minCp = 0;
  if ((b0 & 0xE0u) == 0xC0u) {
    need = 2;
    cp = b0 & 0x1Fu;
    minCp = 0x80u;
  } else if ((b0 & 0xF0u) == 0xE0u) {
    need = 3;
    cp = b0 & 0x0Fu;
    minCp = 0x800u;
  } else if ((b0 & 0xF8u) == 0xF0u) {
    need = 4;
    cp = b0 & 0x07u;
    minCp = 0x10000u;
  } else {
    // 孤立续字节（10xxxxxx）或非法前缀（11111xxx）
    return 0;
  }

  // 校验剩余长度并拼接续字节：每个续字节必须匹配 10xxxxxx，低 6 位为有效载荷。
  if (len < need) return 0;
  for (size_t i = 1; i < need; i++) {
    if ((p[i] & 0xC0u) != 0x80u) return 0;
    cp = (cp << 6) | (p[i] & 0x3Fu);
  }

  // 按 RFC 3629 拒绝过长编码、越界码点（> U+10FFFF）及 UTF-16 代理项（U+D800..U+DFFF）。
  if (cp < minCp || cp > 0x10FFFFu || (cp >= 0xD800u && cp <= 0xDFFFu)) {
    return 0;
  }
  if (outCp != nullptr) *outCp = cp;
  return need;
}

bool utf8IsControl(uint32_t cp) {
  return cp < 0x20u || (cp >= 0x7Fu && cp <= 0x9Fu);
}

bool utf8IsBidiControl(uint32_t cp) {
  return (cp >= 0x202Au && cp <= 0x202Eu) ||
         (cp >= 0x2066u && cp <= 0x2069u);
}
