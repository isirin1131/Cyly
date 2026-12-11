#include "tool/debug.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

[[noreturn]] void cylyInternalError(const char* file, int line,
                                    const char* fmt, ...) {
  fprintf(stderr, "cyly: internal error: %s:%d: ", file, line);
  va_list args;
  va_start(args);
  vfprintf(stderr, fmt, args);
  va_end(args);
  fputc('\n', stderr);
  fflush(stderr);
  abort();
}
