#ifndef Cyly_tool_diag_h
#define Cyly_tool_diag_h

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

#include "tool/debug.h"

// 极简 CLI 诊断输出（直接写 stderr）：
//   - 有源码位置：<path>:<line>: <level>: <msg>，若有源码片段则另起一行打印；
//   - 无源码位置：<level>: <msg>。

typedef enum : uint8_t {
  DIAG_ERROR,
  DIAG_WARNING,
  DIAG_NOTE,
} diagLevel;

typedef struct {
  uint32_t errorCount;
} diag;

#ifdef __cplusplus
extern "C" {
#endif

// 输出带路径、1 起算行号与可选源码片段的诊断（va_list 版本，供其余两个函数调用）。
void diagReportAtV(diag* d, diagLevel level, const char* path, uint32_t line,
                   const char* snippet, size_t snippetLen, const char* fmt,
                   va_list args);

// 输出无源码位置的诊断（如命令行用法、文件 I/O 失败）。
CYLY_PRINTF(3, 4)
void diagReport(diag* d, diagLevel level, const char* fmt, ...);


// 输出带路径、1 起算行号与可选源码片段的诊断。
CYLY_PRINTF(7, 8)
void diagReportAt(diag* d, diagLevel level, const char* path, uint32_t line,
                  const char* snippet, size_t snippetLen, const char* fmt, ...);

#ifdef __cplusplus
}
#endif

#endif
