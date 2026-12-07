#include "diag.h"

#include <stdarg.h>
#include <string.h>

#include "snippet.h"
#include "term.h"

static const char* levelName(DiagLevel level) {
  switch (level) {
    case DIAG_ERROR:   return "error";
    case DIAG_WARNING: return "warning";
    case DIAG_NOTE:    return "note";
  }
  CYLY_UNREACHABLE();
}

static const char* levelColor(DiagLevel level) {
  switch (level) {
    case DIAG_ERROR:   return TERM_RED;
    case DIAG_WARNING: return TERM_YELLOW;
    case DIAG_NOTE:    return TERM_CYAN;
  }
  CYLY_UNREACHABLE();
}

static void countLevel(Diag* diag, DiagLevel level) {
  if (level == DIAG_ERROR) diag->errorCount++;
  if (level == DIAG_WARNING) diag->warningCount++;
}

static void printLevelAndMessage(const Diag* diag, DiagLevel level,
                                 const char* fmt, va_list args) {
  fputc(' ', diag->out);
  termBeginStyle(diag->out, diag->color, levelColor(level));
  fprintf(diag->out, "%s:", levelName(level));
  termEndStyle(diag->out, diag->color);
  fputc(' ', diag->out);
  vfprintf(diag->out, fmt, args);
}

void diagInit(Diag* diag, FILE* out) {
  CYLY_ASSERT(diag != NULL && out != NULL);
  diag->out = out;
  diag->color = termSupportsColor(out);
  diag->errorCount = 0;
  diag->warningCount = 0;
}

bool diagHasErrors(const Diag* diag) {
  return diag != NULL && diag->errorCount > 0;
}

void diagReport(Diag* diag, DiagLevel level, const char* fmt, ...) {
  if (diag == NULL) return;
  countLevel(diag, level);
  termBeginStyle(diag->out, diag->color, TERM_BOLD);
  fputs("cyly:", diag->out);
  termEndStyle(diag->out, diag->color);

  va_list args;
  va_start(args, fmt);
  printLevelAndMessage(diag, level, fmt, args);
  va_end(args);
  fputc('\n', diag->out);
}

void diagFile(Diag* diag, DiagLevel level, const char* path, int systemError,
              const char* fmt, ...) {
  if (diag == NULL) return;
  CYLY_ASSERT(path != NULL);
  countLevel(diag, level);
  termBeginStyle(diag->out, diag->color, TERM_BOLD);
  fprintf(diag->out, "%s:", path);
  termEndStyle(diag->out, diag->color);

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
  if (diag == NULL) return;
  CYLY_ASSERT(loc.path != NULL);
  countLevel(diag, level);
  termBeginStyle(diag->out, diag->color, TERM_BOLD);
  fputs(loc.path, diag->out);
  if (loc.line != 0) {
    fprintf(diag->out, ":%zu", loc.line);
    if (loc.column != 0) fprintf(diag->out, ":%zu", loc.column);
  }
  fputc(':', diag->out);
  termEndStyle(diag->out, diag->color);

  va_list args;
  va_start(args, fmt);
  printLevelAndMessage(diag, level, fmt, args);
  va_end(args);
  fputc('\n', diag->out);

  if (loc.source != NULL && loc.line != 0 && loc.column != 0) {
    diagPrintSnippet(diag->out, diag->color, levelColor(level), loc);
  }
}
