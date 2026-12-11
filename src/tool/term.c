#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include "tool/term.h"

#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

bool termSupportsColor(FILE* out) {
  if (out == nullptr) return false;

  // 遵循 no-color.org 约定：只要 NO_COLOR 非空就关闭彩色输出。
  const char* noColor = getenv("NO_COLOR");
  if (noColor != nullptr && noColor[0] != '\0') return false;

#ifdef _WIN32
  int fd = _fileno(out);
  if (fd < 0 || !_isatty(fd)) return false;
  HANDLE handle = (HANDLE)_get_osfhandle(fd);
  if (handle == INVALID_HANDLE_VALUE) return false;
  DWORD mode = 0;
  if (!GetConsoleMode(handle, &mode)) return false;
  // Windows 控制台需开启虚拟终端处理标志才能解析 ANSI 转义序列。
  if ((mode & ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0) return true;
  return SetConsoleMode(handle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
#else
  // TERM 未设置或为 dumb 时通常不支持 ANSI 颜色。
  const char* term = getenv("TERM");
  if (term == nullptr || strcmp(term, "dumb") == 0) return false;
  int fd = fileno(out);
  return fd >= 0 && isatty(fd) != 0;
#endif
}

void termBeginStyle(FILE* out, bool color, const char* code) {
  if (color) fputs(code, out);
}

void termEndStyle(FILE* out, bool color) {
  if (color) fputs(TERM_RESET, out);
}

void termPrintStyled(FILE* out, bool color, const char* code, const char* text) {
  termBeginStyle(out, color, code);
  fputs(text, out);
  termEndStyle(out, color);
}
