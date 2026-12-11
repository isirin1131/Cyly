#include "tool/utf8.h"

size_t utf8BomLength(const char* bytes, size_t len) {
  if (len >= UTF8_BOM_LEN && (unsigned char)bytes[0] == 0xEFu &&
      (unsigned char)bytes[1] == 0xBBu && (unsigned char)bytes[2] == 0xBFu) {
    return UTF8_BOM_LEN;
  }
  return 0;
}

size_t utf8Decode(const unsigned char* bytes, size_t len, uint32_t* outCp) {
  if (len == 0) return 0;
  unsigned char b0 = bytes[0];
  // 1 字节 ASCII：0xxxxxxx（U+0000..U+007F）
  if (b0 < 0x80) {
    *outCp = b0;
    return 1;
  }

  // 按首字节前缀确定序列长度、首字节有效位，以及防过长编码的最小码点下界：
  //   2 字节：110xxxxx 10xxxxxx                   （U+0080..U+07FF）
  //   3 字节：1110xxxx 10xxxxxx 10xxxxxx          （U+0800..U+FFFF）
  //   4 字节：11110xxx 10xxxxxx 10xxxxxx 10xxxxxx （U+10000..U+10FFFF）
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
    // 孤立续字节（10xxxxxx）或非法前缀（11111xxx）
    return 0;
  }

  // 校验剩余长度并拼接续字节：每个续字节必须匹配 10xxxxxx，低 6 位为有效载荷。
  if (len < need) return 0;
  for (size_t i = 1; i < need; i++) {
    if ((bytes[i] & 0xC0) != 0x80) return 0;
    cp = (cp << 6) | (bytes[i] & 0x3Fu);
  }

  // 按 RFC 3629 拒绝过长编码、越界码点（> U+10FFFF）及 UTF-16 代理项（U+D800..U+DFFF）。
  if (cp < minCp || cp > 0x10FFFFu || (cp >= 0xD800u && cp <= 0xDFFFu)) {
    return 0;
  }
  *outCp = cp;
  return need;
}

bool utf8IsControl(uint32_t cp) {
  return cp < 0x20u || (cp >= 0x7Fu && cp <= 0x9Fu);
}

// 轻量级 wcwidth 近似实现：不依赖 locale，仅覆盖诊断输出常见的 0/2 列宽区间。
size_t utf8CodepointWidth(uint32_t cp) {
  // 0 列宽（不占终端列；须在 2 列宽之前拦截落入 CJK 区的组合标记）：
  if (utf8IsControl(cp) ||                           // C0 / DEL / C1 控制字符
      (cp >= 0x0300u && cp <= 0x036Fu) ||            // 组合用变音符号
      (cp >= 0x1160u && cp <= 0x11FFu) ||            // 谚文中韵与尾音字母（Hangul Jamo）
      (cp >= 0x200Bu && cp <= 0x200Du) ||            // 零宽空格与连接符（ZWSP / ZWNJ / ZWJ）
      (cp >= 0x302Au && cp <= 0x302Du) ||            // 汉字声调组合符
      (cp >= 0x3099u && cp <= 0x309Au) ||            // 日文组合浊音/半浊音符
      (cp >= 0xFE00u && cp <= 0xFE0Fu) ||            // 变体选择符（VS1..VS16）
      cp == UTF8_BOM_CP) {                           // BOM / 零宽不换行空格
    return 0;
  }

  // 2 列宽（East Asian Wide / Fullwidth 与常见 Emoji）：
  if ((cp >= 0x1100u && cp <= 0x115Fu) ||    // 谚文领音字母（Hangul Jamo）
      // 中日韩部首、标点、假名与统一表意文字（排除半角表意空格 U+303F）
      (cp >= 0x2E80u && cp <= 0x9FFFu && cp != 0x303Fu) ||
      (cp >= 0xAC00u && cp <= 0xD7A3u) ||    // 谚文音节（Hangul Syllables）
      (cp >= 0xF900u && cp <= 0xFAFFu) ||    // 中日韩兼容表意文字
      (cp >= 0xFE10u && cp <= 0xFE19u) ||    // 竖排标点形式
      (cp >= 0xFE30u && cp <= 0xFE6Fu) ||    // 中日韩兼容形式与小写变体
      (cp >= 0xFF01u && cp <= 0xFF60u) ||    // 全角 ASCII 与标点
      (cp >= 0xFFE0u && cp <= 0xFFE6u) ||    // 全角货币与符号
      (cp >= 0x1F300u && cp <= 0x1FAFFu) ||  // 常见 Emoji 区块
      (cp >= 0x20000u && cp <= 0x3FFFDu)) {  // SIP / TIP（CJK 扩展 B 及后续表意平面）
    return 2;
  }

  // 其余字符（ASCII、半角符号等）默认按 1 列宽估算。
  return 1;
}
