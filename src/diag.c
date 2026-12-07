#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include "diag.h"

#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

#define ANSI_RESET  "\033[0m"
#define ANSI_BOLD   "\033[1m"
#define ANSI_GUTTER "\033[36m"
#define TAB_WIDTH   4

static const char* levelName(DiagLevel level) {
  switch (level) {
    case DIAG_ERROR:   return "error";
    case DIAG_WARNING: return "warning";
    case DIAG_NOTE:    return "note";
  }
  return "error";
}

static const char* levelColor(DiagLevel level) {
  switch (level) {
    case DIAG_ERROR:   return "\033[1;31m";
    case DIAG_WARNING: return "\033[1;33m";
    case DIAG_NOTE:    return "\033[1;36m";
  }
  return "\033[1;31m";
}

static void countLevel(Diag* diag, DiagLevel level) {
  if (level == DIAG_ERROR) diag->errorCount++;
  if (level == DIAG_WARNING) diag->warningCount++;
}

static void beginStyle(const Diag* diag, const char* code) {
  if (diag->color) fputs(code, diag->out);
}

static void endStyle(const Diag* diag) {
  if (diag->color) fputs(ANSI_RESET, diag->out);
}

static void printLevelAndMessage(const Diag* diag, DiagLevel level,
                                 const char* fmt, va_list args) {
  fputc(' ', diag->out);
  beginStyle(diag, levelColor(level));
  fprintf(diag->out, "%s:", levelName(level));
  endStyle(diag);
  fputc(' ', diag->out);
  vfprintf(diag->out, fmt, args);
}

// 解码一个 UTF-8 码点；合法时返回消耗的字节数（1~4），非法返回 0。
static size_t decodeUtf8(const unsigned char* s, size_t len, uint32_t* outCp) {
  unsigned char b0 = s[0];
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
    if ((s[i] & 0xC0) != 0x80) return 0;
    cp = (cp << 6) | (s[i] & 0x3Fu);
  }
  if (cp < minCp || cp > 0x10FFFFu || (cp >= 0xD800u && cp <= 0xDFFFu)) {
    return 0;
  }
  *outCp = cp;
  return need;
}

// 覆盖常见中日韩、全角符号、emoji 与零宽字符的轻量显示宽度估算。
static size_t codepointWidth(uint32_t cp) {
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
  size_t step = decodeUtf8((const unsigned char*)s, remaining, &cp);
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
  return codepointWidth(cp);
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

static void printSnippet(const Diag* diag, DiagLevel level, DiagLoc loc) {
  const char* lineStart = NULL;
  size_t lineLen = 0;
  if (!findLine(loc.source, loc.line, &lineStart, &lineLen)) return;

  size_t startOffset = loc.column - 1;
  if (startOffset > lineLen) startOffset = lineLen;
  size_t endOffset = startOffset;
  if (loc.length > lineLen - startOffset) {
    endOffset = lineLen;
  } else {
    endOffset = startOffset + loc.length;
  }

  int gutterWidth = lineNumberWidth(loc.line);
  beginStyle(diag, ANSI_GUTTER);
  fprintf(diag->out, " %*zu | ", gutterWidth, loc.line);
  endStyle(diag);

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
    size_t width = printSourceUnit(diag->out, lineStart + offset,
                                   lineLen - offset, visCol, &step);
    if (!haveStart && offset + step > startOffset) {
      caretStart = visCol;
      haveStart = true;
    }
    visCol += width;
    offset += step;
  }
  if (!haveStart) caretStart = visCol;
  if (!haveEnd) caretEnd = visCol;
  fputc('\n', diag->out);

  beginStyle(diag, ANSI_GUTTER);
  fprintf(diag->out, " %*s | ", gutterWidth, "");
  endStyle(diag);
  for (size_t i = 0; i < caretStart; i++) fputc(' ', diag->out);

  size_t caretWidth =
      (loc.length > 0 && caretEnd > caretStart) ? caretEnd - caretStart : 1;
  beginStyle(diag, levelColor(level));
  fputc('^', diag->out);
  for (size_t i = 1; i < caretWidth; i++) fputc('~', diag->out);
  endStyle(diag);
  fputc('\n', diag->out);
}

bool diagSupportsColor(FILE* out) {
  const char* noColor = getenv("NO_COLOR");
  if (noColor != NULL && noColor[0] != '\0') return false;

#ifdef _WIN32
  int fd = _fileno(out);
  if (fd < 0 || !_isatty(fd)) return false;
  HANDLE handle = (HANDLE)_get_osfhandle(fd);
  if (handle == INVALID_HANDLE_VALUE) return false;
  DWORD mode = 0;
  if (!GetConsoleMode(handle, &mode)) return false;
  if ((mode & ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0) return true;
  return SetConsoleMode(handle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
#else
  const char* term = getenv("TERM");
  if (term == NULL || strcmp(term, "dumb") == 0) return false;
  int fd = fileno(out);
  return fd >= 0 && isatty(fd) != 0;
#endif
}

void diagInit(Diag* diag, FILE* out) {
  diag->out = out;
  diag->color = diagSupportsColor(out);
  diag->errorCount = 0;
  diag->warningCount = 0;
}

void diagReport(Diag* diag, DiagLevel level, const char* fmt, ...) {
  countLevel(diag, level);
  beginStyle(diag, ANSI_BOLD);
  fputs("cyly:", diag->out);
  endStyle(diag);

  va_list args;
  va_start(args, fmt);
  printLevelAndMessage(diag, level, fmt, args);
  va_end(args);
  fputc('\n', diag->out);
}

void diagFile(Diag* diag, DiagLevel level, const char* path, int systemError,
              const char* fmt, ...) {
  countLevel(diag, level);
  beginStyle(diag, ANSI_BOLD);
  fprintf(diag->out, "%s:", path);
  endStyle(diag);

  va_list args;
  va_start(args, fmt);
  printLevelAndMessage(diag, level, fmt, args);
  va_end(args);

  if (systemError != 0) {
    fprintf(diag->out, ": %s", strerror(systemError));
  }
  fputc('\n', diag->out);
}

void diagAt(Diag* diag, DiagLevel level, DiagLoc loc, const char* fmt, ...) {
  countLevel(diag, level);
  beginStyle(diag, ANSI_BOLD);
  fputs(loc.path, diag->out);
  if (loc.line != 0) {
    fprintf(diag->out, ":%zu", loc.line);
    if (loc.column != 0) fprintf(diag->out, ":%zu", loc.column);
  }
  fputc(':', diag->out);
  endStyle(diag);

  va_list args;
  va_start(args, fmt);
  printLevelAndMessage(diag, level, fmt, args);
  va_end(args);
  fputc('\n', diag->out);

  if (loc.source != NULL && loc.line != 0 && loc.column != 0) {
    printSnippet(diag, level, loc);
  }
}
