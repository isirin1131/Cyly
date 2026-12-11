#include "diag/diag.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void countLevel(Diag* diag, DiagLevel level) {
  if (level == DIAG_ERROR) diag->errorCount++;
  if (level == DIAG_WARNING) diag->warningCount++;
}

static char* copyString(const char* s) {
  size_t len = strlen(s);
  char* copy = malloc(len + 1);
  if (copy == nullptr) return nullptr;
  memcpy(copy, s, len + 1);
  return copy;
}

static char* formatMessage(const char* fmt, va_list args) {
  va_list copy;
  va_copy(copy, args);
  int needed = vsnprintf(nullptr, 0, fmt, copy);
  va_end(copy);
  if (needed < 0) return nullptr;

  size_t size = (size_t)needed + 1;
  char* buf = malloc(size);
  if (buf == nullptr) return nullptr;
  int written = vsnprintf(buf, size, fmt, args);
  if (written < 0) {
    free(buf);
    return nullptr;
  }
  return buf;
}

static bool reserveSlot(Diag* diag) {
  if (diag->count < diag->capacity) return true;
  size_t newCap = diag->capacity == 0 ? 8 : diag->capacity * 2;
  if (newCap < diag->capacity || newCap > SIZE_MAX / sizeof(Diagnostic)) {
    return false;
  }
  Diagnostic* next = realloc(diag->items, sizeof(Diagnostic) * newCap);
  if (next == nullptr) return false;
  diag->items = next;
  diag->capacity = newCap;
  return true;
}

// 统一诊断记录通道：先记账，再格式化文本并追加结构化条目。
// 若分配失败则置 truncated 标志并无泄漏返回，确保 errorCount 始终准确。
static void recordDiag(Diag* diag, DiagLevel level, DiagLocKind locKind,
                       const char* path, size_t line, size_t column, Span span,
                       const char* fmt, va_list args) {
  countLevel(diag, level);

  char* message = formatMessage(fmt, args);
  if (message == nullptr) {
    diag->truncated = true;
    return;
  }

  char* pathCopy = nullptr;
  if (locKind == DIAG_LOC_PATH) {
    CYLY_ASSERT(path != nullptr);
    pathCopy = copyString(path);
    if (pathCopy == nullptr) {
      free(message);
      diag->truncated = true;
      return;
    }
  }

  if (!reserveSlot(diag)) {
    free(pathCopy);
    free(message);
    diag->truncated = true;
    return;
  }

  diag->items[diag->count++] = (Diagnostic){
      .level = level,
      .locKind = locKind,
      .path = pathCopy,
      .line = line,
      .column = column,
      .span = span,
      .message = message,
  };
}

void diagInit(Diag* diag) {
  CYLY_ASSERT(diag != nullptr);
  *diag = (Diag){};
}

void diagFree(Diag* diag) {
  if (diag == nullptr) return;
  for (size_t i = 0; i < diag->count; i++) {
    free(diag->items[i].path);
    free(diag->items[i].message);
  }
  free(diag->items);
  *diag = (Diag){};
}

bool diagHasErrors(const Diag* diag) {
  return diag != nullptr && diag->errorCount > 0;
}

void diagReport(Diag* diag, DiagLevel level, const char* fmt, ...) {
  if (diag == nullptr) return;
  va_list args;
  va_start(args);
  recordDiag(diag, level, DIAG_LOC_NONE, nullptr, 0, 0, (Span){}, fmt, args);
  va_end(args);
}

void diagAtLoc(Diag* diag, DiagLevel level, const char* path, size_t line,
               size_t column, const char* fmt, ...) {
  if (diag == nullptr) return;
  CYLY_ASSERT(path != nullptr);
  va_list args;
  va_start(args);
  recordDiag(diag, level, DIAG_LOC_PATH, path, line, column, (Span){}, fmt, args);
  va_end(args);
}

void diagAt(Diag* diag, DiagLevel level, Span span, const char* fmt, ...) {
  if (diag == nullptr) return;
  va_list args;
  va_start(args);
  recordDiag(diag, level, DIAG_LOC_SPAN, nullptr, 0, 0, span, fmt, args);
  va_end(args);
}
