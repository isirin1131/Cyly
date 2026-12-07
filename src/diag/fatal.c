#include "diag.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#include "term.h"

static void printPrefix(bool color, const char* tag) {
  termBeginStyle(stderr, color, TERM_BOLD);
  fputs("cyly:", stderr);
  termEndStyle(stderr, color);
  fputc(' ', stderr);
  termBeginStyle(stderr, color, TERM_RED);
  fprintf(stderr, "%s:", tag);
  termEndStyle(stderr, color);
  fputc(' ', stderr);
}

CYLY_NORETURN void fatalError(ExitCode code, const char* fmt, ...) {
  printPrefix(termSupportsColor(stderr), "fatal");
  va_list args;
  va_start(args, fmt);
  vfprintf(stderr, fmt, args);
  va_end(args);
  fputc('\n', stderr);
  fflush(stderr);
  exit((int)code);
}

CYLY_NORETURN void fatalOom(void) {
  fatalError(EXIT_RESOURCE, "内存不足");
}

CYLY_NORETURN void internalError(const char* file, int line,
                                 const char* fmt, ...) {
  printPrefix(termSupportsColor(stderr), "internal error");
  fprintf(stderr, "%s:%d: ", file, line);
  va_list args;
  va_start(args, fmt);
  vfprintf(stderr, fmt, args);
  va_end(args);
  fputc('\n', stderr);
  fflush(stderr);
  abort();
}
