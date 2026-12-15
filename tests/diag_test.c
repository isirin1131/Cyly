#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "diag/diag.h"
#include "diag/render.h"
#include "diag/source_stub.h"
#include "tool/debug.h"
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

// 栈上测试源码仓库：配合 diag/source_stub.h 使用，零堆分配。
typedef struct {
  SourceFile files[8];
  uint32_t lineOffsets[8][32];
  uint32_t count;
} StubSources;

static FileId addStubFile(StubSources* store, const char* path,
                          const char* text, bool stripLeadingBom) {
  CHECK(store->count < 8);
  uint32_t slot = store->count++;
  size_t len = strlen(text);
  uint32_t contentOffset =
      stripLeadingBom ? (uint32_t)utf8BomLength(text, len) : 0;
  uint32_t lineCount = 0;
  store->lineOffsets[slot][lineCount++] = contentOffset;
  for (size_t i = contentOffset; i < len; i++) {
    if (text[i] == '\n') {
      CHECK(lineCount < 32);
      store->lineOffsets[slot][lineCount++] = (uint32_t)(i + 1);
    }
  }
  FileId id = slot + 1;
  store->files[slot] = (SourceFile){
      .id = id,
      .path = path,
      .data = text,
      .length = (uint32_t)len,
      .contentOffset = contentOffset,
      .lineOffsets = store->lineOffsets[slot],
      .lineCount = lineCount,
  };
  return id;
}

static SourceMap asSourceMap(const StubSources* store) {
  return (SourceMap){
      .files = store->files,
      .count = store->count,
  };
}

// 纯数据收集测试：不碰 FILE* 或 SourceMap，直接断言结构化条目与扩容清理。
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

  diagRender(&diag, nullptr, out);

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

  StubSources store = {};
  Diag diag = {};
  diagInit(&diag);

  // BOM + CRLF + 单字符与多字符高亮
  FileId f1 = addStubFile(&store, "a.cy", "\xEF\xBB\xBF@\r\n  \"\\q\";\r\n", true);
  diagAt(&diag, DIAG_ERROR, (Span){f1, 3, 1}, "非法字符");
  diagAt(&diag, DIAG_ERROR, (Span){f1, 8, 4}, "未知的转义序列");

  // 多字节 UTF-8 按单码点 1 列计数
  FileId f2 = addStubFile(&store, "b.cy", "print \"你好\"; @\nprint 1\xEF\xBC\x9B", true);
  diagAt(&diag, DIAG_ERROR, (Span){f2, 16, 1}, "非法字符");
  diagAt(&diag, DIAG_ERROR, (Span){f2, 25, 3}, "非 ASCII 字符");

  // Tab 按 4 列对齐
  FileId f3 = addStubFile(&store, "c.cy", "\t@\na\t@", true);
  diagAt(&diag, DIAG_WARNING, (Span){f3, 1, 1}, "tab1");
  diagAt(&diag, DIAG_NOTE, (Span){f3, 5, 1}, "tab2");

  // 孤立 CR 与 C0 控制字节占位
  FileId f4 = addStubFile(&store, "d.cy", "a\rb\n\x01x", true);
  diagAt(&diag, DIAG_ERROR, (Span){f4, 1, 1}, "lone cr");
  diagAt(&diag, DIAG_ERROR, (Span){f4, 4, 1}, "ctrl byte");

  SourceMap sources = asSourceMap(&store);
  diagRender(&diag, &sources, out);

  const char* expected =
      "a.cy:1:1: error: 非法字符\n"
      " 1 | @\n"
      "   | ^\n"
      "a.cy:2:3: error: 未知的转义序列\n"
      " 2 |   \"\\q\";\n"
      "   |   ^~~~\n"
      "b.cy:1:17: error: 非法字符\n"
      " 1 | print \"你好\"; @\n"
      "   |             ^\n"
      "b.cy:2:8: error: 非 ASCII 字符\n"
      " 2 | print 1；\n"
      "   |        ^\n"
      "c.cy:1:2: warning: tab1\n"
      " 1 |     @\n"
      "   |     ^\n"
      "c.cy:2:3: note: tab2\n"
      " 2 | a   @\n"
      "   |     ^\n"
      "d.cy:1:2: error: lone cr\n"
      " 1 | a<CR>b\n"
      "   |  ^~~~\n"
      "d.cy:2:1: error: ctrl byte\n"
      " 2 | <0x01>x\n"
      "   | ^~~~~~\n";
  checkOutput(out, expected);
  diagFree(&diag);
  CHECK(fclose(out) == 0);
}

static void testEdgeCasesAndGutter() {
  FILE* out = tmpfile();
  if (out == nullptr) { failures++; return; }

  StubSources store = {};
  Diag diag = {};
  diagInit(&diag);

  FileId fAbc = addStubFile(&store, "e.cy", "abc", true);
  FileId fMulti = addStubFile(&store, "e.cy", "ab\ncd", true);
  FileId fTen = addStubFile(&store, "e.cy", "\n\n\n\n\n\n\n\n\nxy", true);

  // 无效 Span 退化为无位置诊断、EOF 点位置、跨行截断、两位数行号对齐与截断提示
  diagAt(&diag, DIAG_ERROR, (Span){}, "no span");
  diagAt(&diag, DIAG_ERROR, (Span){fAbc, 3, 0}, "at eof");
  diagAt(&diag, DIAG_ERROR, (Span){fMulti, 1, 10}, "clamped");
  diagAt(&diag, DIAG_ERROR, (Span){fTen, 10, 1}, "line ten");
  diag.truncated = true;

  SourceMap sources = asSourceMap(&store);
  diagRender(&diag, &sources, out);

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
  CHECK(fclose(out) == 0);
}

static void testRenderOne() {
  FILE* out = tmpfile();
  if (out == nullptr) { failures++; return; }

  StubSources store = {};
  FileId f = addStubFile(&store, "f.cy", "let @;", true);
  Diag diag = {};
  diagInit(&diag);

  diagAt(&diag, DIAG_ERROR, (Span){f, 4, 1}, "bad");
  CHECK(diag.count == 1);
  SourceMap sources = asSourceMap(&store);
  diagRenderOne(&diag.items[0], &sources, out);

  const char* expected =
      "f.cy:1:5: error: bad\n"
      " 1 | let @;\n"
      "   |     ^\n";
  checkOutput(out, expected);
  diagFree(&diag);
  CHECK(fclose(out) == 0);
}

static void testNullGuardsAndHasErrors() {
  CHECK(!diagHasErrors(nullptr));
  diagFree(nullptr);
  diagReport(nullptr, DIAG_ERROR, "ignored");
  diagAtLoc(nullptr, DIAG_ERROR, "x.cy", 0, 0, "ignored");
  diagAt(nullptr, DIAG_ERROR, (Span){}, "ignored");
  diagRender(nullptr, nullptr, nullptr);
  diagRenderOne(nullptr, nullptr, nullptr);

  Diag diag = {};
  diagInit(&diag);
  CHECK(!diagHasErrors(&diag));
  diagReport(&diag, DIAG_WARNING, "warn");
  diagReport(&diag, DIAG_NOTE, "note");
  CHECK(!diagHasErrors(&diag));
  diagReport(&diag, DIAG_ERROR, "err");
  CHECK(diagHasErrors(&diag));
  diagRender(&diag, nullptr, nullptr);
  diagFree(&diag);
}

static void testUtf8Escaping() {
  FILE* rawOut = tmpfile();
  if (rawOut == nullptr) { failures++; return; }

  // 渲染器纵深防御测试：过长编码、UTF-16 代理项、正文 BOM、坏字节、C1 与 BiDi 控制符均安全转义。
  StubSources store = {};
  const char* rawSrc =
      "\xC0\xAF\n"         // off 0..2
      "\xED\xA0\x80\n"     // off 3..6
      "\xEF\xBB\xBFx\n"    // off 7..11
      "\x01\xFF\n"         // off 12..14
      "\xC2\x85@\n"        // off 15..18 ('@' at 17)
      "a\xE2\x80\xAE@\n"   // off 19..24 ('@' at 23)
      "\xE2\x81\xA6@";     // off 25..28 ('@' at 28)
  FileId f = addStubFile(&store, "raw.cy", rawSrc, false);

  Diag diag = {};
  diagInit(&diag);
  diagAt(&diag, DIAG_ERROR, (Span){f, 1, 1}, "overlong");
  diagAt(&diag, DIAG_ERROR, (Span){f, 3, 3}, "surrogate");
  diagAt(&diag, DIAG_ERROR, (Span){f, 7, 3}, "mid bom");
  diagAt(&diag, DIAG_ERROR, (Span){f, 13, 1}, "bad byte");
  diagAt(&diag, DIAG_ERROR, (Span){f, 17, 1}, "c1 control");
  diagAt(&diag, DIAG_ERROR, (Span){f, 23, 1}, "bidi rlo");
  diagAt(&diag, DIAG_ERROR, (Span){f, 25, 3}, "bidi lri");

  SourceMap sources = asSourceMap(&store);
  diagRender(&diag, &sources, rawOut);

  const char* expectedRaw =
      "raw.cy:1:2: error: overlong\n"
      " 1 | <0xC0><0xAF>\n"
      "   |       ^~~~~~\n"
      "raw.cy:2:1: error: surrogate\n"
      " 2 | <0xED><0xA0><0x80>\n"
      "   | ^~~~~~~~~~~~~~~~~~\n"
      "raw.cy:3:1: error: mid bom\n"
      " 3 | <BOM>x\n"
      "   | ^~~~~\n"
      "raw.cy:4:2: error: bad byte\n"
      " 4 | <0x01><0xFF>\n"
      "   |       ^~~~~~\n"
      "raw.cy:5:3: error: c1 control\n"
      " 5 | <U+0085>@\n"
      "   |         ^\n"
      "raw.cy:6:5: error: bidi rlo\n"
      " 6 | a<U+202E>@\n"
      "   |          ^\n"
      "raw.cy:7:1: error: bidi lri\n"
      " 7 | <U+2066>@\n"
      "   | ^~~~~~~~\n";
  checkOutput(rawOut, expectedRaw);
  diagFree(&diag);
  CHECK(fclose(rawOut) == 0);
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
  testUtf8Escaping();
  testNullGuardsAndHasErrors();
  testLevelsAndLocErrors();
  testSnippetsAndAlignment();
  testEdgeCasesAndGutter();
  testRenderOne();
  return failures ? 1 : 0;
}
