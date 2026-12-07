#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include "term.h"

#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

bool termSupportsColor(FILE* out) {
  if (out == NULL) return false;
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

void termBeginStyle(FILE* out, bool color, const char* code) {
  if (color) fputs(code, out);
}

void termEndStyle(FILE* out, bool color) {
  if (color) fputs(TERM_RESET, out);
}
