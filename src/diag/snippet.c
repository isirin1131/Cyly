#include "snippet.h"

#include <stdint.h>
#include <string.h>

#include "term.h"
#include "utf8.h"

#define TAB_WIDTH 4

// 输出源码行中的一个显示单元，返回占用的终端列宽，并通过 *outStep 返回消耗的字节数。
static size_t printSourceUnit(FILE* out, const char* s, size_t remaining,
                              size_t visCol, size_t* outStep) {
  unsigned char b = (unsigned char)s[0];
  if (b == '\t') {
    size_t spaces = TAB_WIDTH - (visCol % TAB_WIDTH);
    for (size_t i = 0; i < spaces; i++) fputc(' ', out);
    *outStep = 1;
    return spaces;
  }
  if (b == '\r') {
    fputs("<CR>", out);
    *outStep = 1;
    return 4;
  }
  if (b < 0x20 || b == 0x7F) {
    fprintf(out, "<0x%02X>", b);
    *outStep = 1;
    return 6;
  }

  uint32_t cp = 0;
  size_t step = utf8Decode((const unsigned char*)s, remaining, &cp);
  if (step == 0) {
    fprintf(out, "<0x%02X>", b);
    *outStep = 1;
    return 6;
  }
  if (cp == 0xFEFFu) {
    fputs("<BOM>", out);
    *outStep = step;
    return 5;
  }
  if (cp >= 0x80u && cp <= 0x9Fu) {
    fprintf(out, "<U+%04X>", (unsigned)cp);
    *outStep = step;
    return 8;
  }

  fwrite(s, 1, step, out);
  *outStep = step;
  return utf8CodepointWidth(cp);
}

static bool findLine(const char* source, size_t targetLine,
                     const char** outStart, size_t* outLength) {
  if (targetLine == 0) return false;
  if (strncmp(source, "\xEF\xBB\xBF", 3) == 0) source += 3;

  const char* p = source;
  size_t line = 1;
  while (line < targetLine) {
    const char* nl = strchr(p, '\n');
    if (nl == NULL) return false;
    p = nl + 1;
    line++;
  }
  const char* end = p;
  while (*end != '\0' && *end != '\n') end++;
  if (end > p && end[-1] == '\r' && *end == '\n') end--;

  *outStart = p;
  *outLength = (size_t)(end - p);
  return true;
}

static int lineNumberWidth(size_t line) {
  int width = 1;
  while (line >= 10) {
    line /= 10;
    width++;
  }
  return width;
}

void diagPrintSnippet(FILE* out, bool color, const char* caretColor, DiagLoc loc) {
  const char* lineStart = NULL;
  size_t lineLen = 0;
  if (!findLine(loc.source, loc.line, &lineStart, &lineLen)) return;

  size_t startOffset = loc.column - 1;
  if (startOffset > lineLen) startOffset = lineLen;
  size_t endOffset =
      loc.length > lineLen - startOffset ? lineLen : startOffset + loc.length;

  int gutterWidth = lineNumberWidth(loc.line);
  termBeginStyle(out, color, TERM_GUTTER);
  fprintf(out, " %*zu | ", gutterWidth, loc.line);
  termEndStyle(out, color);

  // 打印源码行的同时记录高亮起止列，保证 tab、宽字符与控制符占位绝对对齐。
  size_t visCol = 0;
  size_t caretStart = 0;
  size_t caretEnd = 0;
  bool haveStart = false;
  bool haveEnd = false;
  size_t offset = 0;
  while (offset < lineLen) {
    if (!haveEnd && offset >= endOffset) {
      caretEnd = visCol;
      haveEnd = true;
    }
    size_t step = 0;
    size_t width = printSourceUnit(out, lineStart + offset, lineLen - offset,
                                   visCol, &step);
    if (!haveStart && offset + step > startOffset) {
      caretStart = visCol;
      haveStart = true;
    }
    visCol += width;
    offset += step;
  }
  if (!haveStart) caretStart = visCol;
  if (!haveEnd) caretEnd = visCol;
  fputc('\n', out);

  termBeginStyle(out, color, TERM_GUTTER);
  fprintf(out, " %*s | ", gutterWidth, "");
  termEndStyle(out, color);
  for (size_t i = 0; i < caretStart; i++) fputc(' ', out);

  size_t caretWidth =
      (loc.length > 0 && caretEnd > caretStart) ? caretEnd - caretStart : 1;
  termBeginStyle(out, color, caretColor);
  fputc('^', out);
  for (size_t i = 1; i < caretWidth; i++) fputc('~', out);
  termEndStyle(out, color);
  fputc('\n', out);
}
