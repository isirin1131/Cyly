#ifndef Cyly_diag_snippet_h
#define Cyly_diag_snippet_h

// diag 模块内部头文件；外部请统一包含 "diag/diag.h"。

#include <stdbool.h>
#include <stdio.h>

#include "diag.h"

// 渲染 loc 所在源码行并用 ^ / ~ 标出高亮列范围。
// loc.source 须非 NULL，loc.line 与 loc.column 均须大于 0；行号越界时静默返回。
void diagPrintSnippet(FILE* out, bool color, const char* caretColor, DiagLoc loc);

#endif
