#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "diag/diag.h"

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
  char actual[4096];
  readStream(f, actual, sizeof(actual));
  if (strcmp(actual, expected) != 0) {
    fprintf(stderr, "output mismatch:\n--- actual ---\n%s--- expected ---\n%s---\n",
            actual, expected);
    failures++;
  }
}

static void testLevelsAndFileErrors(void) {
  FILE* out = tmpfile();
  if (out == NULL) { failures++; return; }

  Diag diag;
  diagInit(&diag, out);
  CHECK(!diag.color); // tmpfile 不是 TTY，默认关闭彩色。

  diagReport(&diag, DIAG_ERROR, "用法：cyly <%s>", "path");
  diagReport(&diag, DIAG_WARNING, "未使用的选项 %d", 1);
  diagReport(&diag, DIAG_NOTE, "仅供参考");
  diagFile(&diag, DIAG_ERROR, "input.cy", 0, "内存不足");

  // 使用传入的 errno，不读取输出时的全局 errno。
  errno = ERANGE;
  diagFile(&diag, DIAG_ERROR, "input.cy", EDOM, "未能完整读取源文件");

  CHECK(diag.errorCount == 3);
  CHECK(diag.warningCount == 1);

  char expected[1024];
  snprintf(expected, sizeof(expected),
           "cyly: error: 用法：cyly <path>\n"
           "cyly: warning: 未使用的选项 1\n"
           "cyly: note: 仅供参考\n"
           "input.cy: error: 内存不足\n"
           "input.cy: error: 未能完整读取源文件: %s\n",
           strerror(EDOM));
  checkOutput(out, expected);
  CHECK(fclose(out) == 0);
}

static void testSnippetsAndAlignment(void) {
  FILE* out = tmpfile();
  if (out == NULL) { failures++; return; }

  Diag diag;
  diagInit(&diag, out);

  // BOM + CRLF + 单字符与多字符高亮
  const char* src1 = "\xEF\xBB\xBF@\r\n  \"\\q\";\r\n";
  diagAt(&diag, DIAG_ERROR, (DiagLoc){"a.cy", src1, 1, 1, 1}, "非法字符");
  diagAt(&diag, DIAG_ERROR, (DiagLoc){"a.cy", src1, 2, 3, 4}, "未知的转义序列");

  // 中文双宽字符与全角分号对齐
  const char* src2 = "print \"你好\"; @\nprint 1\xEF\xBC\x9B";
  diagAt(&diag, DIAG_ERROR, (DiagLoc){"b.cy", src2, 1, 17, 1}, "非法字符");
  diagAt(&diag, DIAG_ERROR, (DiagLoc){"b.cy", src2, 2, 8, 3}, "非 ASCII 字符");

  // Tab 按 4 列对齐
  const char* src3 = "\t@\na\t@";
  diagAt(&diag, DIAG_WARNING, (DiagLoc){"c.cy", src3, 1, 2, 1}, "tab1");
  diagAt(&diag, DIAG_NOTE, (DiagLoc){"c.cy", src3, 2, 3, 1}, "tab2");

  // 孤立 CR、文件中部 BOM、非法 UTF-8 与控制字节占位
  const char* src4 = "a\rb\n\xEF\xBB\xBFx\n\x01\xFF";
  diagAt(&diag, DIAG_ERROR, (DiagLoc){"d.cy", src4, 1, 2, 1}, "lone cr");
  diagAt(&diag, DIAG_ERROR, (DiagLoc){"d.cy", src4, 2, 1, 3}, "mid bom");
  diagAt(&diag, DIAG_ERROR, (DiagLoc){"d.cy", src4, 3, 2, 1}, "bad byte");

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
  CHECK(fclose(out) == 0);
}

static void testEdgeCasesAndGutter(void) {
  FILE* out = tmpfile();
  if (out == NULL) { failures++; return; }

  Diag diag;
  diagInit(&diag, out);

  // 无源码、省略列号、EOF 位置、跨行截断、越界行号、两位数行号对齐
  diagAt(&diag, DIAG_ERROR, (DiagLoc){"e.cy", NULL, 2, 3, 1}, "no source");
  diagAt(&diag, DIAG_ERROR, (DiagLoc){"e.cy", "abc", 1, 0, 1}, "no col");
  diagAt(&diag, DIAG_ERROR, (DiagLoc){"e.cy", "abc", 1, 4, 0}, "at eof");
  diagAt(&diag, DIAG_ERROR, (DiagLoc){"e.cy", "ab\ncd", 1, 2, 10}, "clamped");
  diagAt(&diag, DIAG_ERROR, (DiagLoc){"e.cy", "ab", 9, 1, 1}, "oob line");
  diagAt(&diag, DIAG_ERROR,
         (DiagLoc){"e.cy", "\n\n\n\n\n\n\n\n\nxy", 10, 2, 1}, "line ten");

  const char* expected =
      "e.cy:2:3: error: no source\n"
      "e.cy:1: error: no col\n"
      "e.cy:1:4: error: at eof\n"
      " 1 | abc\n"
      "   |    ^\n"
      "e.cy:1:2: error: clamped\n"
      " 1 | ab\n"
      "   |  ^\n"
      "e.cy:9:1: error: oob line\n"
      "e.cy:10:2: error: line ten\n"
      " 10 | xy\n"
      "    |  ^\n";
  checkOutput(out, expected);
  CHECK(fclose(out) == 0);
}

static void testColorOutput(void) {
  FILE* out = tmpfile();
  if (out == NULL) { failures++; return; }

  Diag diag;
  diagInit(&diag, out);
  diag.color = true;

  diagAt(&diag, DIAG_ERROR, (DiagLoc){"f.cy", "let @;", 1, 5, 1}, "bad");
  const char* expected =
      "\033[1mf.cy:1:5:\033[0m \033[1;31merror:\033[0m bad\n"
      "\033[36m 1 | \033[0mlet @;\n"
      "\033[36m   | \033[0m    \033[1;31m^\033[0m\n";
  checkOutput(out, expected);
  CHECK(fclose(out) == 0);
}

static void testNullDiagAndHasErrors(void) {
  CHECK(!diagHasErrors(NULL));
  diagReport(NULL, DIAG_ERROR, "ignored");
  diagFile(NULL, DIAG_ERROR, "x.cy", EDOM, "ignored");
  diagAt(NULL, DIAG_ERROR, (DiagLoc){"x.cy", "a", 1, 1, 1}, "ignored");

  FILE* out = tmpfile();
  if (out == NULL) { failures++; return; }
  Diag diag;
  diagInit(&diag, out);
  CHECK(!diagHasErrors(&diag));
  diagReport(&diag, DIAG_WARNING, "warn");
  diagReport(&diag, DIAG_NOTE, "note");
  CHECK(!diagHasErrors(&diag));
  diagReport(&diag, DIAG_ERROR, "err");
  CHECK(diagHasErrors(&diag));
  CHECK(fclose(out) == 0);
}

static void testUtf8Snippets(void) {
  FILE* out = tmpfile();
  if (out == NULL) { failures++; return; }

  Diag diag;
  diagInit(&diag, out);

  // 过长编码、UTF-16 代理项按非法字节转义；4 字节 emoji 按 2 列对齐。
  const char* src = "\xC0\xAF\n\xED\xA0\x80\n\xF0\x9F\x98\x80@";
  diagAt(&diag, DIAG_ERROR, (DiagLoc){"u.cy", src, 1, 2, 1}, "overlong");
  diagAt(&diag, DIAG_ERROR, (DiagLoc){"u.cy", src, 2, 1, 3}, "surrogate");
  diagAt(&diag, DIAG_ERROR, (DiagLoc){"u.cy", src, 3, 5, 1}, "emoji");

  const char* expected =
      "u.cy:1:2: error: overlong\n"
      " 1 | <0xC0><0xAF>\n"
      "   |       ^~~~~~\n"
      "u.cy:2:1: error: surrogate\n"
      " 2 | <0xED><0xA0><0x80>\n"
      "   | ^~~~~~~~~~~~~~~~~~\n"
      "u.cy:3:5: error: emoji\n"
      " 3 | \xF0\x9F\x98\x80@\n"
      "   |   ^\n";
  checkOutput(out, expected);
  CHECK(fclose(out) == 0);
}

int main(int argc, char* argv[]) {
  if (argc == 2) {
    if (strcmp(argv[1], "--fatal") == 0) {
      fatalError(EXIT_USAGE, "致命参数错误 %d", 42);
    }
    if (strcmp(argv[1], "--oom") == 0) {
      fatalOom();
    }
    if (strcmp(argv[1], "--ice") == 0) {
      CYLY_ICE("坏状态 %s", "boom");
    }
    if (strcmp(argv[1], "--unreachable") == 0) {
      CYLY_UNREACHABLE();
    }
    if (strcmp(argv[1], "--assert") == 0) {
      int value = 0;
      CYLY_ASSERT(value != 0);
    }
    return 2;
  }

  testUtf8Snippets();
  testNullDiagAndHasErrors();
  testLevelsAndFileErrors();
  testSnippetsAndAlignment();
  testEdgeCasesAndGutter();
  testColorOutput();
  return failures ? 1 : 0;
}
