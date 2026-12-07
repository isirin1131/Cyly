// scanner 的跨平台行为测试。
// 测试输入全部在代码里用转义构造，不依赖磁盘上的样例文件，
// 因此不会被 Git 的 autocrlf 或编辑器悄悄改掉换行符和 BOM。

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "scanner.h"

static int failures = 0;

#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
              #cond);                                                  \
      failures++;                                                      \
    }                                                                  \
  } while (0)

#define MAX_TOKENS 64

static int scanAllWithDiag(const char* path, const char* source, Token* tokens,
                           Diag* diag) {
  initScanner(path, source, diag);
  int n = 0;
  for (;;) {
    Token t = scanToken();
    tokens[n++] = t;
    if (t.type == TOKEN_EOF || n == MAX_TOKENS) break;
  }
  return n;
}

static int scanAll(const char* source, Token* tokens) {
  return scanAllWithDiag(NULL, source, tokens, NULL);
}

static int hasError(const Token* tokens, int n, size_t* line) {
  for (int i = 0; i < n; i++) {
    if (tokens[i].type == TOKEN_ERROR) {
      if (line) *line = tokens[i].line;
      return 1;
    }
  }
  return 0;
}

static void readStream(FILE* f, char* buf, size_t cap) {
  CHECK(fseek(f, 0, SEEK_SET) == 0);
  size_t n = fread(buf, 1, cap - 1, f);
  buf[n] = '\0';
}

// LF / CRLF / BOM / 末尾无换行：token 序列、词素、行号必须完全一致。
static void testLineEndingsAndBom(void) {
  const char* variants[] = {
      "var a = 1;\n// note\nprint \"hi\";\n",
      "var a = 1;\r\n// note\r\nprint \"hi\";\r\n",
      "\xEF\xBB\xBFvar a = 1;\n// note\nprint \"hi\";\n",
      "\xEF\xBB\xBFvar a = 1;\r\n// note\r\nprint \"hi\";\r\n",
      "var a = 1;\n// note\nprint \"hi\";",
  };
  Token expected[MAX_TOKENS];
  int expectedCount = scanAll(variants[0], expected);
  CHECK(expectedCount == 9);
  CHECK(!hasError(expected, expectedCount, NULL));
  CHECK(expected[5].type == TOKEN_PRINT && expected[5].line == 3);

  for (size_t v = 1; v < sizeof(variants) / sizeof(variants[0]); v++) {
    Token actual[MAX_TOKENS];
    int count = scanAll(variants[v], actual);
    CHECK(count == expectedCount);
    for (int i = 0; i < count && i < expectedCount; i++) {
      CHECK(actual[i].type == expected[i].type);
      // 末尾无换行时 EOF 本来就在上一行，只比较非 EOF token 的行号
      if (actual[i].type != TOKEN_EOF) CHECK(actual[i].line == expected[i].line);
      CHECK(actual[i].length == expected[i].length);
      CHECK(memcmp(actual[i].start, expected[i].start, actual[i].length) == 0);
    }
  }
}

// 用户写的 "\r" 转义：词素保持原文，解码后才是 CR 字节。
static void testEscapeIsPreserved(void) {
  Token t[MAX_TOKENS];
  int n = scanAll("\"a\\rb\"", t);
  CHECK(n == 2 && t[0].type == TOKEN_STRING);
  CHECK(t[0].length == 6 && memcmp(t[0].start, "\"a\\rb\"", 6) == 0);

  char out[16];
  size_t len = 0;
  CHECK(decodeStringLiteral(&t[0], out, &len));
  CHECK(len == 3 && memcmp(out, "a\rb", 3) == 0);

  n = scanAll("\"q\\\"x\\\\\"", t); // "q\"x\\"
  CHECK(n == 2 && t[0].type == TOKEN_STRING);
  CHECK(decodeStringLiteral(&t[0], out, &len));
  CHECK(len == 4 && memcmp(out, "q\"x\\", 4) == 0);

  FILE* errStream = tmpfile();
  CHECK(errStream != NULL);
  if (errStream != NULL) {
    Diag diag;
    diagInit(&diag, errStream);
    n = scanAllWithDiag(NULL, "\"\\q\" print", t, &diag);
    CHECK(n == 3 && t[0].type == TOKEN_ERROR);
    CHECK(t[0].length == 4 && memcmp(t[0].start, "\"\\q\"", 4) == 0);
    CHECK(t[1].type == TOKEN_PRINT); // 消耗整个错误字符串后继续扫描。
    CHECK(diag.errorCount == 1);
    char text[512];
    readStream(errStream, text, sizeof(text));
    CHECK(strstr(text, "<input>:1:1: error: 未知的转义序列\n") != NULL);
    CHECK(fclose(errStream) == 0);
  }

  // 直接传入含未知转义的 token 时返回 false 且 *outLength 归零。
  len = 99;
  CHECK(!decodeStringLiteral(&t[0], out, &len));
  CHECK(len == 0);

  n = scanAll("\"a\\0b\"", t);
  CHECK(t[0].type == TOKEN_STRING);
  CHECK(decodeStringLiteral(&t[0], out, &len));
  CHECK(len == 3 && memcmp(out, "a\0b", 3) == 0);
}

static void testRawLineBreakInStringIsError(void) {
  Token t[MAX_TOKENS];
  size_t line = 0;
  CHECK(hasError(t, scanAll("\"a\nb\"", t), &line) && line == 1);
  CHECK(hasError(t, scanAll("\"a\r\nb\"", t), &line) && line == 1);
  CHECK(hasError(t, scanAll("\"a\\\nb\"", t), &line) && line == 1);
  CHECK(hasError(t, scanAll("\"abc", t), NULL)); // 缺少结束引号
}

static void testLoneCrIsError(void) {
  Token t[MAX_TOKENS];
  CHECK(hasError(t, scanAll("var a = 1;\rprint a;", t), NULL));
}

static void testNonAscii(void) {
  Token t[MAX_TOKENS];
  // 字符串和注释里允许任意 UTF-8
  CHECK(!hasError(t, scanAll("print \"你好\"; // 注释\n", t), NULL));

  // 代码中的全角分号：整个字符算一个错误
  int n = scanAll("print 1\xEF\xBC\x9B", t); // print 1；
  int errors = 0;
  for (int i = 0; i < n; i++) errors += t[i].type == TOKEN_ERROR;
  CHECK(errors == 1);

  // 文件中间的 BOM 是错误
  CHECK(hasError(t, scanAll("var a;\n\xEF\xBB\xBFvar b;", t), NULL));
}

static void testErrorLocationsAndDiagnostics(void) {
  FILE* errStream = tmpfile();
  if (errStream == NULL) { failures++; return; }
  Diag diag;
  diagInit(&diag, errStream);

  const char* source = "\xEF\xBB\xBF@\r\n  \xEF\xBC\x9B\r\"\\q\"";
  Token t[MAX_TOKENS];
  int n = scanAllWithDiag("test.cy", source, t, &diag);
  CHECK(n == 5 && diag.errorCount == 4);
  CHECK(t[0].type == TOKEN_ERROR && t[0].start == source + 3 && t[0].length == 1);
  CHECK(t[0].line == 1 && t[0].column == 1);
  CHECK(t[1].type == TOKEN_ERROR && t[1].start == source + 8 && t[1].length == 3);
  CHECK(t[1].line == 2 && t[1].column == 3);
  CHECK(t[2].type == TOKEN_ERROR && t[2].line == 2 && t[2].column == 6);
  CHECK(t[3].type == TOKEN_ERROR && t[3].line == 2 && t[3].column == 7);

  n = scanAllWithDiag("test.cy", "\n  \"missing", t, &diag);
  CHECK(n == 2 && t[0].type == TOKEN_ERROR);
  CHECK(t[0].line == 2 && t[0].column == 3);
  CHECK(t[0].length == 8 && memcmp(t[0].start, "\"missing", 8) == 0);

  n = scanAllWithDiag("test.cy", "\"bad\n", t, &diag);
  CHECK(n == 2 && t[0].type == TOKEN_ERROR);
  CHECK(diag.errorCount == 6);

  char text[2048];
  readStream(errStream, text, sizeof(text));
  const char* expected =
      "test.cy:1:1: error: 非法字符\n"
      " 1 | @\n"
      "   | ^\n"
      "test.cy:2:3: error: 代码中出现非 ASCII 字符（只允许出现在字符串和注释中）\n"
      " 2 |   ；<CR>\"\\q\"\n"
      "   |   ^~\n"
      "test.cy:2:6: error: 不支持单独的 CR 换行，请使用 LF 或 CRLF\n"
      " 2 |   ；<CR>\"\\q\"\n"
      "   |     ^~~~\n"
      "test.cy:2:7: error: 未知的转义序列\n"
      " 2 |   ；<CR>\"\\q\"\n"
      "   |         ^~~~\n"
      "test.cy:2:3: error: 字符串缺少结束引号\n"
      " 2 |   \"missing\n"
      "   |   ^~~~~~~~\n"
      "test.cy:1:1: error: 字符串不能直接换行，请使用 \\n\n"
      " 1 | \"bad\n"
      "   | ^~~~\n";
  CHECK(strcmp(text, expected) == 0);
  CHECK(fclose(errStream) == 0);
}

int main(void) {
  testLineEndingsAndBom();
  testEscapeIsPreserved();
  testRawLineBreakInStringIsError();
  testLoneCrIsError();
  testNonAscii();
  testErrorLocationsAndDiagnostics();

  if (failures > 0) {
    fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  printf("all scanner tests passed\n");
  return 0;
}
