#ifndef Cyly_diag_h
#define Cyly_diag_h

#include <stddef.h>
#include <stdint.h>

#include "source/span.h"
#include "tool/debug.h"

// 纯数据诊断收集与记账接口（仅依赖 source/span.h 与 tool/debug.h）：
//   - 不绑定 FILE*、终端色彩或 SourceMap；终端渲染见 "diag/render.h"；
//   - 所有记录入口均接收 Diag*，diag 为 nullptr 时静默忽略。

typedef enum : uint8_t {
  DIAG_ERROR,
  DIAG_WARNING,
  DIAG_NOTE,
} DiagLevel;

// 诊断附带的位置种类：无位置、纯路径/行列、或源码区间 Span。
typedef enum : uint8_t {
  DIAG_LOC_NONE,
  DIAG_LOC_PATH,
  DIAG_LOC_SPAN,
} DiagLocKind;

// 单条已记录的诊断条目（纯数据，由所属 Diag 统一拥有并释放）。
typedef struct {
  DiagLevel level;
  DiagLocKind locKind;
  char* path;    // DIAG_LOC_PATH 时为拥有的路径副本，其余为 nullptr。
  size_t line;   // DIAG_LOC_PATH 时的 1-based 行号（0 表示省略）。
  size_t column; // DIAG_LOC_PATH 时的 1-based 字节列（0 表示省略）。
  Span span;     // DIAG_LOC_SPAN 时的源码字节区间（渲染时再查 SourceMap）。
  char* message; // 拥有的完整诊断消息（以 '\0' 结尾）。
} Diagnostic;

// 诊断收集器：保存结构化诊断列表与错误/警告计数。
typedef struct {
  Diagnostic* items;
  size_t count;
  size_t capacity;
  size_t errorCount;
  size_t warningCount;
  bool truncated; // 收集阶段遭遇 OOM、部分条目未能保存时置 true。
} Diag;

#ifdef __cplusplus
extern "C" {
#endif

// 初始化空的诊断收集器；diag 须非 nullptr。
void diagInit(Diag* diag);

// 释放 diag 拥有的全部诊断条目与消息文本，并重置为空状态；diag 为 nullptr 时忽略。
void diagFree(Diag* diag);

// diag 为 nullptr 时返回 false。
[[nodiscard]] bool diagHasErrors(const Diag* diag);

// 记录无文件位置诊断（diag 为 nullptr 时忽略）。
CYLY_PRINTF(3, 4)
void diagReport(Diag* diag, DiagLevel level, const char* fmt, ...);

// 记录纯路径/行列诊断（不附带源码片段）：path 须非 nullptr，
// line 为 0 时省略行号与列号，column 为 0 时省略列号；diag 为 nullptr 时忽略。
CYLY_PRINTF(6, 7)
void diagAtLoc(Diag* diag, DiagLevel level, const char* path, size_t line,
               size_t column, const char* fmt, ...);

// 记录源码区间诊断（渲染阶段再向 SourceMap 解析行列并绘制片段）；diag 为 nullptr 时忽略。
CYLY_PRINTF(4, 5)
void diagAt(Diag* diag, DiagLevel level, Span span, const char* fmt, ...);

#ifdef __cplusplus
}
#endif

#endif
