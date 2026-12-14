#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include "tool/term.h"

#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <io.h>
#include <stdint.h>
#include <windows.h>

#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#else
#include <unistd.h>
#endif

static bool envNonEmpty(const char* name) {
  const char* val = getenv(name);
  return val != nullptr && val[0] != '\0';
}

#ifdef _WIN32
// 若 out 指向原生 Win32 控制台，输出其句柄与当前控制台模式（自动排除管道、文件与 NUL）。
static bool queryConsoleMode(FILE* out, HANDLE* outHandle, DWORD* outMode) {
  int fd = _fileno(out);
  if (fd < 0) return false;
  intptr_t raw = _get_osfhandle(fd);
  if (raw == -1) return false;
  HANDLE handle = (HANDLE)raw;
  if (handle == nullptr || handle == INVALID_HANDLE_VALUE) return false;
  if (!GetConsoleMode(handle, outMode)) return false;
  *outHandle = handle;
  return true;
}
#endif

void termPrepareColor(FILE* out) {
#ifdef _WIN32
  if (out == nullptr) return;
  HANDLE handle = nullptr;
  DWORD mode = 0;
  if (queryConsoleMode(out, &handle, &mode) &&
      (mode & ENABLE_VIRTUAL_TERMINAL_PROCESSING) == 0) {
    (void)SetConsoleMode(handle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
  }
#else
  (void)out;
#endif
}

bool termSupportsColor(FILE* out) {
  if (out == nullptr) return false;

  // 遵循 CPython 3.13 Lib/_colorize.py 与 no-color.org / force-color.org 约定：
  // NO_COLOR 与 FORCE_COLOR 均为非空即生效，且 NO_COLOR 优先于 FORCE_COLOR。
  if (envNonEmpty("NO_COLOR")) return false;
  if (envNonEmpty("FORCE_COLOR")) {
    termPrepareColor(out);
    return true;
  }

  // TERM 显式为空串或 dumb 时关闭彩色；Windows 原生控制台通常未设置 TERM，
  // 因此仅在 POSIX 分支额外要求 TERM 已设置。
  const char* term = getenv("TERM");
  if (term != nullptr && (term[0] == '\0' || strcmp(term, "dumb") == 0)) {
    return false;
  }

#ifdef _WIN32
  HANDLE handle = nullptr;
  DWORD mode = 0;
  if (!queryConsoleMode(out, &handle, &mode)) return false;
  if ((mode & ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0) return true;
  return SetConsoleMode(handle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
#else
  if (term == nullptr) return false;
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
