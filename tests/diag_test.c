#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "diag/diag.h"
#include "diag/render.h"
#include "source/source.h"
#include "tool/debug.h"
#include "tool/term.h"

static int failures = 0;

#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
              #cond);                                                  \
      failures++;                                                      \
    }                                                                  \
  } while (0)

static void readStream(FILE* f, char* buf, size_t cap) {
  CHECK(fseek(f, 0, SEEK_SET) == 0);
  size_t n = fread(buf, 1, cap - 1, f);
  buf[n] = '\0';
}

static void checkOutput(FILE* f, const char* expected) {
  char actual[4096] = {};
  readStream(f, actual, sizeof(actual));
  if (strcmp(actual, expected) != 0) {
    fprintf(stderr, "output mismatch:\n--- actual ---\n%s--- expected ---\n%s---\n",
            actual, expected);
    failures++;
  }
}

static FileId addSource(SourceMap* map, const char* path, const char* text) {
  FileId id = FILE_ID_INVALID;
  SourceError err = {};
  CHECK(sourceMapAddMemory(map, path, text, strlen(text), &id, &err));
  return id;
}

// 纯数据收集测试：不碰 FILE*、终端或 SourceMap，直接断言结构化条目与扩容清理。
static void testStructuredCollection() {
  Diag diag = {};
  diagInit(&diag);
  CHECK(!diagHasErrors(&diag) && diag.count == 0 && !diag.truncated);

  char mutablePath[] = "tmp.cy";
  diagReport(&diag, DIAG_WARNING, "warn %d", 1);
  diagAtLoc(&diag, DIAG_NOTE, mutablePath, 3, 7, "note here");
  mutablePath[0] = 'X'; // 验证 diagAtLoc 保存了路径独立副本。
  for (int i = 0; i < 8; i++) {
    diagAt(&diag, DIAG_ERROR, (Span){1, (uint32_t)i, 2}, "err #%d", i);
  }

  CHECK(diag.count == 10 && diag.capacity >= 10);
  CHECK(diag.errorCount == 8 && diag.warningCount == 1 && diagHasErrors(&diag));

  CHECK(diag.items[0].level == DIAG_WARNING &&
        diag.items[0].locKind == DIAG_LOC_NONE &&
        diag.items[0].path == nullptr &&
        strcmp(diag.items[0].message, "warn 1") == 0);
  CHECK(diag.items[1].level == DIAG_NOTE &&
        diag.items[1].locKind == DIAG_LOC_PATH &&
        strcmp(diag.items[1].path, "tmp.cy") == 0 &&
        diag.items[1].line == 3 && diag.items[1].column == 7 &&
        strcmp(diag.items[1].message, "note here") == 0);
  CHECK(diag.items[2].level == DIAG_ERROR &&
        diag.items[2].locKind == DIAG_LOC_SPAN &&
        diag.items[2].span.file == 1 && diag.items[2].span.offset == 0 &&
        diag.items[2].span.length == 2 &&
        strcmp(diag.items[2].message, "err #0") == 0);

  diagFree(&diag);
  CHECK(diag.items == nullptr && diag.count == 0 && diag.errorCount == 0);
}

static void testLevelsAndLocErrors() {
  FILE* out = tmpfile();
  if (out == nullptr) { failures++; return; }

  Diag diag = {};
  diagInit(&diag);

  diagReport(&diag, DIAG_ERROR, "用法：cyly <%s>", "path");
  diagReport(&diag, DIAG_WARNING, "未使用的选项 %d", 1);
  diagReport(&diag, DIAG_NOTE, "仅供参考");
  diagAtLoc(&diag, DIAG_ERROR, "input.cy", 0, 0, "内存不足");
  diagAtLoc(&diag, DIAG_ERROR, "input.cy", 0, 0, "未能完整读取源文件: %s",
            strerror(EDOM));
  diagAtLoc(&diag, DIAG_ERROR, "nul.cy", 2, 0, "仅行号错误");
  diagAtLoc(&diag, DIAG_ERROR, "nul.cy", 2, 5, "源文件包含实际 NUL 字节");

  CHECK(diag.errorCount == 5);
  CHECK(diag.warningCount == 1);

  // tmpfile 不是 TTY，DIAG_COLOR_AUTO 应自动关闭彩色。
  diagRender(&diag, nullptr, out, DIAG_COLOR_AUTO);

  char expected[1024] = {};
  snprintf(expected, sizeof(expected),
           "cyly: error: 用法：cyly <path>\n"
           "cyly: warning: 未使用的选项 1\n"
           "cyly: note: 仅供参考\n"
           "input.cy: error: 内存不足\n"
           "input.cy: error: 未能完整读取源文件: %s\n"
           "nul.cy:2: error: 仅行号错误\n"
           "nul.cy:2:5: error: 源文件包含实际 NUL 字节\n",
           strerror(EDOM));
  checkOutput(out, expected);
  diagFree(&diag);
  CHECK(fclose(out) == 0);
}

static void testSnippetsAndAlignment() {
  FILE* out = tmpfile();
  if (out == nullptr) { failures++; return; }

  SourceMap sources = {};
  sourceMapInit(&sources);
  Diag diag = {};
  diagInit(&diag);

  // BOM + CRLF + 单字符与多字符高亮
  FileId f1 = addSource(&sources, "a.cy", "\xEF\xBB\xBF@\r\n  \"\\q\";\r\n");
  diagAt(&diag, DIAG_ERROR, (Span){f1, 3, 1}, "非法字符");
  diagAt(&diag, DIAG_ERROR, (Span){f1, 8, 4}, "未知的转义序列");

  // 中文双宽字符与全角分号对齐
  FileId f2 = addSource(&sources, "b.cy", "print \"你好\"; @\nprint 1\xEF\xBC\x9B");
  diagAt(&diag, DIAG_ERROR, (Span){f2, 16, 1}, "非法字符");
  diagAt(&diag, DIAG_ERROR, (Span){f2, 25, 3}, "非 ASCII 字符");

  // Tab 按 4 列对齐
  FileId f3 = addSource(&sources, "c.cy", "\t@\na\t@");
  diagAt(&diag, DIAG_WARNING, (Span){f3, 1, 1}, "tab1");
  diagAt(&diag, DIAG_NOTE, (Span){f3, 5, 1}, "tab2");

  // 孤立 CR、文件中部 BOM、非法 UTF-8 与控制字节占位
  FileId f4 = addSource(&sources, "d.cy", "a\rb\n\xEF\xBB\xBFx\n\x01\xFF");
  diagAt(&diag, DIAG_ERROR, (Span){f4, 1, 1}, "lone cr");
  diagAt(&diag, DIAG_ERROR, (Span){f4, 4, 3}, "mid bom");
  diagAt(&diag, DIAG_ERROR, (Span){f4, 10, 1}, "bad byte");

  diagRender(&diag, &sources, out, DIAG_COLOR_NEVER);

  const char* expected =
      "a.cy:1:1: error: 非法字符\n"
      " 1 | @\n"
      "   | ^\n"
      "a.cy:2:3: error: 未知的转义序列\n"
      " 2 |   \"\\q\";\n"
      "   |   ^~~~\n"
      "b.cy:1:17: error: 非法字符\n"
      " 1 | print \"你好\"; @\n"
      "   |               ^\n"
      "b.cy:2:8: error: 非 ASCII 字符\n"
      " 2 | print 1；\n"
      "   |        ^~\n"
      "c.cy:1:2: warning: tab1\n"
      " 1 |     @\n"
      "   |     ^\n"
      "c.cy:2:3: note: tab2\n"
      " 2 | a   @\n"
      "   |     ^\n"
      "d.cy:1:2: error: lone cr\n"
      " 1 | a<CR>b\n"
      "   |  ^~~~\n"
      "d.cy:2:1: error: mid bom\n"
      " 2 | <BOM>x\n"
      "   | ^~~~~\n"
      "d.cy:3:2: error: bad byte\n"
      " 3 | <0x01><0xFF>\n"
      "   |       ^~~~~~\n";
  checkOutput(out, expected);
  diagFree(&diag);
  sourceMapFree(&sources);
  CHECK(fclose(out) == 0);
}

static void testEdgeCasesAndGutter() {
  FILE* out = tmpfile();
  if (out == nullptr) { failures++; return; }

  SourceMap sources = {};
  sourceMapInit(&sources);
  Diag diag = {};
  diagInit(&diag);

  FileId fAbc = addSource(&sources, "e.cy", "abc");
  FileId fMulti = addSource(&sources, "e.cy", "ab\ncd");
  FileId fTen = addSource(&sources, "e.cy", "\n\n\n\n\n\n\n\n\nxy");

  // 无效 Span 退化为无位置诊断、EOF 点位置、跨行截断、两位数行号对齐与截断提示
  diagAt(&diag, DIAG_ERROR, (Span){}, "no span");
  diagAt(&diag, DIAG_ERROR, (Span){fAbc, 3, 0}, "at eof");
  diagAt(&diag, DIAG_ERROR, (Span){fMulti, 1, 10}, "clamped");
  diagAt(&diag, DIAG_ERROR, (Span){fTen, 10, 1}, "line ten");
  diag.truncated = true;

  diagRender(&diag, &sources, out, DIAG_COLOR_NEVER);

  const char* expected =
      "cyly: error: no span\n"
      "e.cy:1:4: error: at eof\n"
      " 1 | abc\n"
      "   |    ^\n"
      "e.cy:1:2: error: clamped\n"
      " 1 | ab\n"
      "   |  ^\n"
      "e.cy:10:2: error: line ten\n"
      " 10 | xy\n"
      "    |  ^\n"
      "cyly: note: 内存不足，部分诊断消息未能完整记录\n";
  checkOutput(out, expected);
  diagFree(&diag);
  sourceMapFree(&sources);
  CHECK(fclose(out) == 0);
}

static void testColorOutputAndRenderOne() {
  FILE* out = tmpfile();
  if (out == nullptr) { failures++; return; }

  SourceMap sources = {};
  sourceMapInit(&sources);
  FileId f = addSource(&sources, "f.cy", "let @;");
  Diag diag = {};
  diagInit(&diag);

  diagAt(&diag, DIAG_ERROR, (Span){f, 4, 1}, "bad");
  CHECK(diag.count == 1);
  diagRenderOne(&diag.items[0], &sources, out, DIAG_COLOR_ALWAYS);

  const char* expected =
      "\033[1mf.cy:1:5:\033[0m \033[1;31merror:\033[0m bad\n"
      "\033[36m 1 | \033[0mlet @;\n"
      "\033[36m   | \033[0m    \033[1;31m^\033[0m\n";
  checkOutput(out, expected);
  diagFree(&diag);
  sourceMapFree(&sources);
  CHECK(fclose(out) == 0);
}

static void testNullGuardsAndHasErrors() {
  CHECK(!diagHasErrors(nullptr));
  diagFree(nullptr);
  diagReport(nullptr, DIAG_ERROR, "ignored");
  diagAtLoc(nullptr, DIAG_ERROR, "x.cy", 0, 0, "ignored");
  diagAt(nullptr, DIAG_ERROR, (Span){}, "ignored");
  diagRender(nullptr, nullptr, nullptr, DIAG_COLOR_AUTO);
  diagRenderOne(nullptr, nullptr, nullptr, DIAG_COLOR_AUTO);

  Diag diag = {};
  diagInit(&diag);
  CHECK(!diagHasErrors(&diag));
  diagReport(&diag, DIAG_WARNING, "warn");
  diagReport(&diag, DIAG_NOTE, "note");
  CHECK(!diagHasErrors(&diag));
  diagReport(&diag, DIAG_ERROR, "err");
  CHECK(diagHasErrors(&diag));
  diagRender(&diag, nullptr, nullptr, DIAG_COLOR_AUTO);
  CHECK(!termSupportsColor(nullptr));
  termPrepareColor(nullptr);
  diagFree(&diag);
}

static void testUtf8Snippets() {
  FILE* out = tmpfile();
  if (out == nullptr) { failures++; return; }

  SourceMap sources = {};
  sourceMapInit(&sources);
  Diag diag = {};
  diagInit(&diag);

  // 过长编码、UTF-16 代理项按非法字节转义；C1 控制码点转 <U+XXXX>；
  // 4 字节 emoji 按 2 列对齐；日文组合浊音（U+3099）、谚文中韵（U+1161）、
  // 变体选择符（U+FE0F）按 0 列宽对齐。
  const char* src =
      "\xC0\xAF\n"                  // off 0..2
      "\xED\xA0\x80\n"              // off 3..6
      "\xF0\x9F\x98\x80@\n"         // off 7..12 ('@' at 11)
      "\xE3\x81\x8B\xE3\x82\x99@\n" // off 13..20 ('@' at 19)
      "\xE1\x84\x80\xE1\x85\xA1@\n" // off 21..28 ('@' at 27)
      "a\xEF\xB8\x8F@\n"            // off 29..34 ('@' at 33)
      "\xC2\x85@";                  // off 35..37 ('@' at 37)
  FileId f = addSource(&sources, "u.cy", src);
  diagAt(&diag, DIAG_ERROR, (Span){f, 1, 1}, "overlong");
  diagAt(&diag, DIAG_ERROR, (Span){f, 3, 3}, "surrogate");
  diagAt(&diag, DIAG_ERROR, (Span){f, 11, 1}, "emoji");
  diagAt(&diag, DIAG_ERROR, (Span){f, 19, 1}, "kana combining");
  diagAt(&diag, DIAG_ERROR, (Span){f, 27, 1}, "hangul jamo");
  diagAt(&diag, DIAG_ERROR, (Span){f, 33, 1}, "var selector");
  diagAt(&diag, DIAG_ERROR, (Span){f, 37, 1}, "c1 control");

  diagRender(&diag, &sources, out, DIAG_COLOR_NEVER);

  const char* expected =
      "u.cy:1:2: error: overlong\n"
      " 1 | <0xC0><0xAF>\n"
      "   |       ^~~~~~\n"
      "u.cy:2:1: error: surrogate\n"
      " 2 | <0xED><0xA0><0x80>\n"
      "   | ^~~~~~~~~~~~~~~~~~\n"
      "u.cy:3:5: error: emoji\n"
      " 3 | \xF0\x9F\x98\x80@\n"
      "   |   ^\n"
      "u.cy:4:7: error: kana combining\n"
      " 4 | \xE3\x81\x8B\xE3\x82\x99@\n"
      "   |   ^\n"
      "u.cy:5:7: error: hangul jamo\n"
      " 5 | \xE1\x84\x80\xE1\x85\xA1@\n"
      "   |   ^\n"
      "u.cy:6:5: error: var selector\n"
      " 6 | a\xEF\xB8\x8F@\n"
      "   |  ^\n"
      "u.cy:7:3: error: c1 control\n"
      " 7 | <U+0085>@\n"
      "   |         ^\n";
  checkOutput(out, expected);
  diagFree(&diag);
  sourceMapFree(&sources);
  CHECK(fclose(out) == 0);
}

int main(int argc, char* argv[]) {
  if (argc == 2) {
    if (strcmp(argv[1], "--ice") == 0) {
      CYLY_ICE("坏状态 %s", "boom");
    }
    if (strcmp(argv[1], "--assert") == 0) {
      int value = 0;
      CYLY_ASSERT(value != 0);
      int touched = 0;
      CYLY_ASSERT(++touched == 0);
      return touched == 0 ? 0 : 3;
    }
    return 2;
  }

  testStructuredCollection();
  testUtf8Snippets();
  testNullGuardsAndHasErrors();
  testLevelsAndLocErrors();
  testSnippetsAndAlignment();
  testEdgeCasesAndGutter();
  testColorOutputAndRenderOne();
  return failures ? 1 : 0;
}
