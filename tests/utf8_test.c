#include <stdio.h>
#include <stdint.h>

#include "tool/utf8.h"

static int failures = 0;

#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
              #cond);                                                  \
      failures++;                                                      \
    }                                                                  \
  } while (0)

static void checkDecodeValid(const char* bytes, size_t len, size_t expectStep,
                             uint32_t expectCp) {
  uint32_t cp = 0xDEADBEEFu;
  CHECK(utf8Decode(bytes, len, &cp) == expectStep);
  CHECK(cp == expectCp);
  CHECK(utf8Decode(bytes, len, nullptr) == expectStep);
}

static void checkDecodeInvalid(const char* bytes, size_t len) {
  uint32_t cp = 0x12345678u;
  CHECK(utf8Decode(bytes, len, &cp) == 0);
  CHECK(cp == 0x12345678u);
  CHECK(utf8Decode(bytes, len, nullptr) == 0);
}

static void testBomLength() {
  CHECK(utf8BomLength(nullptr, 0) == 0);
  CHECK(utf8BomLength(nullptr, 3) == 0);
  CHECK(utf8BomLength("", 0) == 0);
  CHECK(utf8BomLength("\xEF", 1) == 0);
  CHECK(utf8BomLength("\xEF\xBB", 2) == 0);
  CHECK(utf8BomLength("\xEF\xBB\xBF", 2) == 0);
  CHECK(utf8BomLength("\xEF\xBB\xBF", 3) == UTF8_BOM_LEN);
  CHECK(utf8BomLength("\xEF\xBB\xBF" "abc", 6) == UTF8_BOM_LEN);
  CHECK(utf8BomLength("\xEE\xBB\xBF", 3) == 0);
  CHECK(utf8BomLength("\xEF\xBA\xBF", 3) == 0);
  CHECK(utf8BomLength("\xEF\xBB\xBE", 3) == 0);
  CHECK(utf8BomLength("\xFF\xFE\x00", 3) == 0); // UTF-16 LE BOM
  CHECK(utf8BomLength("\xFE\xFF\x00", 3) == 0); // UTF-16 BE BOM
}

static void testDecodeValidBoundaries() {
  // 1 字节 ASCII 边界（含 NUL 与 DEL）
  checkDecodeValid("\x00", 1, 1, 0x0000u);
  checkDecodeValid("A", 1, 1, 'A');
  checkDecodeValid("\x7F", 1, 1, 0x007Fu);
  checkDecodeValid("AB", 2, 1, 'A');

  // 2 字节边界：U+0080 .. U+07FF
  checkDecodeValid("\xC2\x80", 2, 2, 0x0080u);
  checkDecodeValid("\xDF\xBF", 2, 2, 0x07FFu);
  checkDecodeValid("\xC2\xA9" "!", 3, 2, 0x00A9u);

  // 3 字节边界：U+0800 .. U+D7FF 与 U+E000 .. U+FFFF
  checkDecodeValid("\xE0\xA0\x80", 3, 3, 0x0800u);
  checkDecodeValid("\xE4\xB8\xAD", 3, 3, 0x4E2Du);
  checkDecodeValid("\xED\x9F\xBF", 3, 3, 0xD7FFu);
  checkDecodeValid("\xEE\x80\x80", 3, 3, 0xE000u);
  checkDecodeValid("\xEF\xBB\xBF", 3, 3, UTF8_BOM_CP);
  checkDecodeValid("\xEF\xBF\xBF", 3, 3, 0xFFFFu);

  // 4 字节边界：U+10000 .. U+10FFFF
  checkDecodeValid("\xF0\x90\x80\x80", 4, 4, 0x10000u);
  checkDecodeValid("\xF0\x9F\x98\x80", 4, 4, 0x1F600u);
  checkDecodeValid("\xF4\x8F\xBF\xBF", 4, 4, 0x10FFFFu);
  checkDecodeValid("\xF4\x8F\xBF\xBF" "x", 5, 4, 0x10FFFFu);
}

static void testDecodeInvalidBoundaries() {
  // 空指针与空输入
  checkDecodeInvalid(nullptr, 0);
  checkDecodeInvalid(nullptr, 4);
  checkDecodeInvalid("", 0);
  checkDecodeInvalid("A", 0);

  // 孤立续字节与非法首字节
  checkDecodeInvalid("\x80", 1);
  checkDecodeInvalid("\xBF", 1);
  checkDecodeInvalid("\xC0", 1);
  checkDecodeInvalid("\xC1", 1);
  checkDecodeInvalid("\xF5\x80\x80\x80", 4);
  checkDecodeInvalid("\xF8\x88\x80\x80\x80", 5);
  checkDecodeInvalid("\xFF", 1);

  // 截断序列
  checkDecodeInvalid("\xC2", 1);
  checkDecodeInvalid("\xE4\xB8", 2);
  checkDecodeInvalid("\xF0\x9F\x98", 3);

  // 损坏续字节（非 10xxxxxx）
  checkDecodeInvalid("\xC2\x7F", 2);
  checkDecodeInvalid("\xC2\xC0", 2);
  checkDecodeInvalid("\xE4\x7F\xAD", 3);
  checkDecodeInvalid("\xE4\xB8\x00", 3);
  checkDecodeInvalid("\xF0\x9F\x98\xC0", 4);

  // 过长编码（2 / 3 / 4 字节）
  checkDecodeInvalid("\xC0\x80", 2);
  checkDecodeInvalid("\xC0\xAF", 2);
  checkDecodeInvalid("\xC1\xBF", 2);
  checkDecodeInvalid("\xE0\x80\x80", 3);
  checkDecodeInvalid("\xE0\x9F\xBF", 3);
  checkDecodeInvalid("\xF0\x80\x80\x80", 4);
  checkDecodeInvalid("\xF0\x8F\xBF\xBF", 4);

  // UTF-16 代理项（U+D800 .. U+DFFF）
  checkDecodeInvalid("\xED\xA0\x80", 3); // U+D800
  checkDecodeInvalid("\xED\xAF\xBF", 3); // U+DBFF
  checkDecodeInvalid("\xED\xB0\x80", 3); // U+DC00
  checkDecodeInvalid("\xED\xBF\xBF", 3); // U+DFFF

  // 越界码点（> U+10FFFF）
  checkDecodeInvalid("\xF4\x90\x80\x80", 4); // U+110000
  checkDecodeInvalid("\xF7\xBF\xBF\xBF", 4); // U+1FFFFF
}

static void testPredicates() {
  // utf8IsControl 精确覆盖 C0 (0x00..0x1F)、DEL (0x7F) 与 C1 (0x80..0x9F)。
  for (uint32_t c = 0x00u; c <= 0x1Fu; c++) CHECK(utf8IsControl(c));
  CHECK(!utf8IsControl(0x20u));
  CHECK(!utf8IsControl(0x7Eu));
  for (uint32_t c = 0x7Fu; c <= 0x9Fu; c++) CHECK(utf8IsControl(c));
  CHECK(!utf8IsControl(0xA0u));
  CHECK(!utf8IsControl(0x202Eu));
  CHECK(!utf8IsControl(0x10FFFFu));
  CHECK(!utf8IsControl(UINT32_MAX));

  // utf8IsBidiControl 精确覆盖 U+202A..U+202E 与 U+2066..U+2069，不误伤 LRM/RLM/ALM。
  CHECK(!utf8IsBidiControl(0x061Cu));
  CHECK(!utf8IsBidiControl(0x200Eu));
  CHECK(!utf8IsBidiControl(0x200Fu));
  CHECK(!utf8IsBidiControl(0x2029u));
  for (uint32_t c = 0x202Au; c <= 0x202Eu; c++) CHECK(utf8IsBidiControl(c));
  CHECK(!utf8IsBidiControl(0x202Fu));
  CHECK(!utf8IsBidiControl(0x2065u));
  for (uint32_t c = 0x2066u; c <= 0x2069u; c++) CHECK(utf8IsBidiControl(c));
  CHECK(!utf8IsBidiControl(0x206Au));
}

int main() {
  testBomLength();
  testDecodeValidBoundaries();
  testDecodeInvalidBoundaries();
  testPredicates();
  return failures ? 1 : 0;
}
