#ifndef Cyly_diag_term_h
#define Cyly_diag_term_h

// diag 模块内部头文件；外部请统一包含 "diag/diag.h"。

#include <stdbool.h>
#include <stdio.h>

#define TERM_RESET  "\033[0m"
#define TERM_BOLD   "\033[1m"
#define TERM_RED    "\033[1;31m"
#define TERM_YELLOW "\033[1;33m"
#define TERM_CYAN   "\033[1;36m"
#define TERM_GUTTER "\033[36m"

// 检查输出流是否适合启用 ANSI 彩色（考虑 TTY、NO_COLOR、TERM 与 Windows 控制台）。
bool termSupportsColor(FILE* out);

// color 为 true 时向 out 输出 ANSI 样式序列；为 false 时不输出。
void termBeginStyle(FILE* out, bool color, const char* code);
void termEndStyle(FILE* out, bool color);

#endif
