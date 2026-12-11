// scanner 的跨平台行为测试。
// 测试输入全部在代码里用转义构造，不依赖磁盘上的样例文件，
// 因此不会被 Git 的 autocrlf 或编辑器悄悄改掉换行符和 BOM。

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "diag/render.h"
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

static constexpr int MAX_TOKENS = 64;

static int scanAllWithDiag(SourceMap* sources, const char* path,
                           const char* text, Token* tokens, Diag* diag) {
  FileId fileId = FILE_ID_INVALID;
  SourceError err = {};
  CHECK(sourceMapAddMemory(sources, path, text, strlen(text), &fileId, &err));
  const SourceFile* file = sourceMapGet(sources, fileId);
  CHECK(file != nullptr);
  if (file == nullptr) return 0;

  initScanner(file, diag);
  int n = 0;
  for (;;) {
    Token t = scanToken();
    tokens[n++] = t;
    if (t.type == TOKEN_EOF || n == MAX_TOKENS) break;
  }
  return n;
}

static int scanAll(SourceMap* sources, const char* text, Token* tokens) {
  return scanAllWithDiag(sources, nullptr, text, tokens, nullptr);
}

static size_t tokenLine(const SourceMap* sources, Token token) {
  const SourceFile* file = sourceMapGet(sources, token.span.file);
  CHECK(file != nullptr);
  return sourceFilePos(file, token.span.offset).line;
}

static size_t tokenColumn(const SourceMap* sources, Token token) {
  const SourceFile* file = sourceMapGet(sources, token.span.file);
  CHECK(file != nullptr);
  return sourceFilePos(file, token.span.offset).column;
}

static bool hasError(const SourceMap* sources, const Token* tokens, int n,
                     size_t* line) {
  for (int i = 0; i < n; i++) {
    if (tokens[i].type == TOKEN_ERROR) {
      if (line != nullptr) *line = tokenLine(sources, tokens[i]);
      return true;
    }
  }
  return false;
}

static void readStream(FILE* f, char* buf, size_t cap) {
  CHECK(fseek(f, 0, SEEK_SET) == 0);
  size_t n = fread(buf, 1, cap - 1, f);
  buf[n] = '\0';
}

// LF / CRLF / BOM / 末尾无换行：token 序列、词素、行号必须完全一致。
static void testLineEndingsAndBom() {
  const char* variants[] = {
      "var a = 1;\n// note\nprint \"hi\";\n",
      "var a = 1;\r\n// note\r\nprint \"hi\";\r\n",
      "\xEF\xBB\xBFvar a = 1;\n// note\nprint \"hi\";\n",
      "\xEF\xBB\xBFvar a = 1;\r\n// note\r\nprint \"hi\";\r\n",
      "var a = 1;\n// note\nprint \"hi\";",
  };
  SourceMap sources = {};
  sourceMapInit(&sources);

  Token expected[MAX_TOKENS] = {};
  int expectedCount = scanAll(&sources, variants[0], expected);
  CHECK(expectedCount == 9);
  CHECK(!hasError(&sources, expected, expectedCount, nullptr));
  CHECK(expected[5].type == TOKEN_PRINT && tokenLine(&sources, expected[5]) == 3);

  for (size_t v = 1; v < sizeof(variants) / sizeof(variants[0]); v++) {
    Token actual[MAX_TOKENS] = {};
    int count = scanAll(&sources, variants[v], actual);
    CHECK(count == expectedCount);
    for (int i = 0; i < count && i < expectedCount; i++) {
      CHECK(actual[i].type == expected[i].type);
      // 末尾无换行时 EOF 本来就在上一行，只比较非 EOF token 的行号
      if (actual[i].type != TOKEN_EOF) {
        CHECK(tokenLine(&sources, actual[i]) == tokenLine(&sources, expected[i]));
      }
      CHECK(actual[i].span.length == expected[i].span.length);
      const char* actualText = sourceSpanText(&sources, actual[i].span);
      const char* expectedText = sourceSpanText(&sources, expected[i].span);
      CHECK(actualText != nullptr && expectedText != nullptr);
      if (actualText != nullptr && expectedText != nullptr) {
        CHECK(memcmp(actualText, expectedText, actual[i].span.length) == 0);
      }
    }
  }
  sourceMapFree(&sources);
}

// 用户写的 "\r" 转义：词素保持原文，解码后才是 CR 字节。
static void testEscapeIsPreserved() {
  SourceMap sources = {};
  sourceMapInit(&sources);

  Token t[MAX_TOKENS] = {};
  int n = scanAll(&sources, "\"a\\rb\"", t);
  CHECK(n == 2 && t[0].type == TOKEN_STRING);
  const char* raw = sourceSpanText(&sources, t[0].span);
  CHECK(t[0].span.length == 6 && raw != nullptr && memcmp(raw, "\"a\\rb\"", 6) == 0);

  char out[16] = {};
  size_t len = 0;
  CHECK(decodeStringLiteral(raw, t[0].span.length, out, &len));
  CHECK(len == 3 && memcmp(out, "a\rb", 3) == 0);

  n = scanAll(&sources, "\"q\\\"x\\\\\"", t); // "q\"x\\"
  CHECK(n == 2 && t[0].type == TOKEN_STRING);
  raw = sourceSpanText(&sources, t[0].span);
  CHECK(decodeStringLiteral(raw, t[0].span.length, out, &len));
  CHECK(len == 4 && memcmp(out, "q\"x\\", 4) == 0);

  // 直接校验纯数据 Diag 收集结果，无需借助临时文件。
  Diag diag = {};
  diagInit(&diag);
  n = scanAllWithDiag(&sources, nullptr, "\"\\q\" print", t, &diag);
  CHECK(n == 3 && t[0].type == TOKEN_ERROR);
  raw = sourceSpanText(&sources, t[0].span);
  CHECK(t[0].span.length == 4 && raw != nullptr && memcmp(raw, "\"\\q\"", 4) == 0);
  CHECK(t[1].type == TOKEN_PRINT); // 消耗整个错误字符串后继续扫描。
  CHECK(diag.errorCount == 1 && diag.count == 1);
  if (diag.count == 1) {
    CHECK(diag.items[0].level == DIAG_ERROR);
    CHECK(diag.items[0].locKind == DIAG_LOC_SPAN);
    CHECK(diag.items[0].span.file == t[0].span.file &&
          diag.items[0].span.offset == t[0].span.offset &&
          diag.items[0].span.length == t[0].span.length);
    CHECK(strcmp(diag.items[0].message, "未知的转义序列") == 0);
  }
  diagFree(&diag);

  // 直接传入含未知转义的字面量时返回 false 且 *outLength 归零。
  len = 99;
  raw = sourceSpanText(&sources, t[0].span);
  CHECK(!decodeStringLiteral(raw, t[0].span.length, out, &len));
  CHECK(len == 0);

  n = scanAll(&sources, "\"a\\0b\"", t);
  CHECK(t[0].type == TOKEN_STRING);
  raw = sourceSpanText(&sources, t[0].span);
  CHECK(decodeStringLiteral(raw, t[0].span.length, out, &len));
  CHECK(len == 3 && memcmp(out, "a\0b", 3) == 0);

  sourceMapFree(&sources);
}

static void testRawLineBreakInStringIsError() {
  SourceMap sources = {};
  sourceMapInit(&sources);
  Token t[MAX_TOKENS] = {};
  size_t line = 0;
  CHECK(hasError(&sources, t, scanAll(&sources, "\"a\nb\"", t), &line) && line == 1);
  CHECK(hasError(&sources, t, scanAll(&sources, "\"a\r\nb\"", t), &line) && line == 1);
  CHECK(hasError(&sources, t, scanAll(&sources, "\"a\\\nb\"", t), &line) && line == 1);
  CHECK(hasError(&sources, t, scanAll(&sources, "\"abc", t), nullptr)); // 缺少结束引号
  sourceMapFree(&sources);
}

static void testLoneCrIsError() {
  SourceMap sources = {};
  sourceMapInit(&sources);
  Token t[MAX_TOKENS] = {};
  CHECK(hasError(&sources, t, scanAll(&sources, "var a = 1;\rprint a;", t), nullptr));
  sourceMapFree(&sources);
}

static void testNonAscii() {
  SourceMap sources = {};
  sourceMapInit(&sources);
  Token t[MAX_TOKENS] = {};
  // 字符串和注释里允许任意 UTF-8
  CHECK(!hasError(&sources, t, scanAll(&sources, "print \"你好\"; // 注释\n", t), nullptr));

  // 代码中的全角分号：整个字符算一个错误
  int n = scanAll(&sources, "print 1\xEF\xBC\x9B", t); // print 1；
  int errors = 0;
  for (int i = 0; i < n; i++) errors += t[i].type == TOKEN_ERROR;
  CHECK(errors == 1);

  // 文件中间的 BOM 是错误
  CHECK(hasError(&sources, t, scanAll(&sources, "var a;\n\xEF\xBB\xBFvar b;", t), nullptr));
  sourceMapFree(&sources);
}

static void testErrorLocationsAndDiagnostics() {
  FILE* errStream = tmpfile();
  if (errStream == nullptr) { failures++; return; }

  SourceMap sources = {};
  sourceMapInit(&sources);
  Diag diag = {};
  diagInit(&diag);

  const char* source = "\xEF\xBB\xBF@\r\n  \xEF\xBC\x9B\r\"\\q\"";
  Token t[MAX_TOKENS] = {};
  int n = scanAllWithDiag(&sources, "test.cy", source, t, &diag);
  CHECK(n == 5 && diag.errorCount == 4);
  CHECK(t[0].type == TOKEN_ERROR && t[0].span.offset == 3 && t[0].span.length == 1);
  CHECK(tokenLine(&sources, t[0]) == 1 && tokenColumn(&sources, t[0]) == 1);
  CHECK(t[1].type == TOKEN_ERROR && t[1].span.offset == 8 && t[1].span.length == 3);
  CHECK(tokenLine(&sources, t[1]) == 2 && tokenColumn(&sources, t[1]) == 3);
  CHECK(t[2].type == TOKEN_ERROR && tokenLine(&sources, t[2]) == 2 &&
        tokenColumn(&sources, t[2]) == 6);
  CHECK(t[3].type == TOKEN_ERROR && tokenLine(&sources, t[3]) == 2 &&
        tokenColumn(&sources, t[3]) == 7);

  n = scanAllWithDiag(&sources, "test.cy", "\n  \"missing", t, &diag);
  CHECK(n == 2 && t[0].type == TOKEN_ERROR);
  CHECK(tokenLine(&sources, t[0]) == 2 && tokenColumn(&sources, t[0]) == 3);
  const char* raw = sourceSpanText(&sources, t[0].span);
  CHECK(t[0].span.length == 8 && raw != nullptr && memcmp(raw, "\"missing", 8) == 0);

  n = scanAllWithDiag(&sources, "test.cy", "\"bad\n", t, &diag);
  CHECK(n == 2 && t[0].type == TOKEN_ERROR);
  CHECK(diag.errorCount == 6 && diag.count == 6);

  diagRender(&diag, &sources, errStream, DIAG_COLOR_NEVER);

  char text[2048] = {};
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
  diagFree(&diag);
  sourceMapFree(&sources);
  CHECK(fclose(errStream) == 0);
}

int main() {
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
