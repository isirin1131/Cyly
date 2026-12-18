#include "tool/diag.h"

#include <stdio.h>

void diagReportAtV(diag* d, diagLevel level, const char* path, uint32_t line,
                   const char* snippet, size_t snippetLen, const char* fmt,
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
  if (snippetLen > 0) {
    fputs("  ", stderr);
    fwrite(snippet, 1, snippetLen, stderr);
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
                  const char* snippet, size_t snippetLen, const char* fmt, ...) {
  va_list args;
  va_start(args);
  diagReportAtV(d, level, path, line, snippet, snippetLen, fmt, args);
  va_end(args);
}
