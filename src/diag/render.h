#ifndef Cyly_diag_render_h
#define Cyly_diag_render_h

#include <stdint.h>
#include <stdio.h>

#include "diag/diag.h"
#include "source/source.h"

// 诊断终端渲染层（第 2 层）：
//   顺向消费纯数据 Diag 与 SourceMap，独占全部头行排版、ANSI 着色、
//   UTF-8 视觉列对齐与单行源码片段 ^~~~ 指示器绘制。

typedef enum : uint8_t {
  DIAG_COLOR_AUTO = 0, // 自动探测目标流终端能力（TTY / NO_COLOR / TERM）。
  DIAG_COLOR_ALWAYS,   // 强制输出 ANSI 颜色序列。
  DIAG_COLOR_NEVER,    // 强制输出纯文本。
} DiagColorMode;

#ifdef __cplusplus
extern "C" {
#endif

// 将单条诊断渲染到 out；item 或 out 为 nullptr 时静默返回。
// sources 可为 nullptr；若 Span 无法在 sources 中解析，退化为无位置头行。
void diagRenderOne(const Diagnostic* item, const SourceMap* sources, FILE* out,
                   DiagColorMode colorMode);

// 按记录顺序将 diag 中的全部诊断渲染到 out；diag 或 out 为 nullptr 时静默返回。
// 若收集阶段因 OOM 发生截断，末尾补输出一条提示。
void diagRender(const Diag* diag, const SourceMap* sources, FILE* out,
                DiagColorMode colorMode);

#ifdef __cplusplus
}
#endif

#endif
