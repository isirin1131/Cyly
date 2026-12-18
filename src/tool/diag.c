#include "tool/diag.h"

#include <stdio.h>

void diagReportAtV(diag* d, diagLevel level, const char* path, uint32_t line,
                   const char* tail, size_t tailLen, const char* fmt,
                   va_list args) {
  static const char* const NAMES[] = {
      [DIAG_ERROR] = "error",
      [DIAG_WARNING] = "warning",
      [DIAG_NOTE] = "note",
  };
  if (level == DIAG_ERROR) d->errorCount++;
  if (path != nullptr && line > 0) fprintf(stderr, "%s:%u: ", path, line);
  fprintf(stderr, "%s: ", NAMES[level]);
  vfprintf(stderr, fmt, args);
  fputc('\n', stderr);
  if (tailLen > 0) {
    fputs("  ", stderr);
    fwrite(tail, 1, tailLen, stderr);
    fputc('\n', stderr);
  }
}

void diagReport(diag* d, diagLevel level, const char* fmt, ...) {
  va_list args;
  va_start(args);
  diagReportAtV(d, level, nullptr, 0, nullptr, 0, fmt, args);
  va_end(args);
}

void diagReportAt(diag* d, diagLevel level, const char* path, uint32_t line,
                  const char* tail, size_t tailLen, const char* fmt, ...) {
  va_list args;
  va_start(args);
  diagReportAtV(d, level, path, line, tail, tailLen, fmt, args);
  va_end(args);
}
