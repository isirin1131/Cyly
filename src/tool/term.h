#ifndef Cyly_tool_term_h
#define Cyly_tool_term_h

#include <stdio.h>

// 常用 ANSI SGR 样式转义序列。
[[maybe_unused]] static constexpr char TERM_RESET[]  = "\033[0m";
[[maybe_unused]] static constexpr char TERM_BOLD[]   = "\033[1m";
[[maybe_unused]] static constexpr char TERM_RED[]    = "\033[1;31m";
[[maybe_unused]] static constexpr char TERM_YELLOW[] = "\033[1;33m";
[[maybe_unused]] static constexpr char TERM_CYAN[]   = "\033[1;36m";
[[maybe_unused]] static constexpr char TERM_GUTTER[] = "\033[36m";

#ifdef __cplusplus
extern "C" {
#endif

// 按 CPython 3.13 约定检查输出流是否适合启用 ANSI 彩色：
// 环境变量优先级为 NO_COLOR（非空即禁用）> FORCE_COLOR（非空即强制启用）> TERM，
// 随后探测目标流是否为支持 ANSI 的终端（POSIX TTY 或 Windows 控制台）。
// 注意：在 Windows 原生控制台上会调用 SetConsoleMode 尝试开启虚拟终端处理标志。
[[nodiscard]] bool termSupportsColor(FILE* out);

// 在强制输出 ANSI 彩色前准备工作：若为 Windows 原生控制台，尝试开启
// ENABLE_VIRTUAL_TERMINAL_PROCESSING（有修改控制台模式的副作用）；其余平台与流无操作。
void termPrepareColor(FILE* out);

// color 为 true 时向 out 输出 ANSI 样式序列；为 false 时不输出。
void termBeginStyle(FILE* out, bool color, const char* code);
void termEndStyle(FILE* out, bool color);

// 以指定样式输出单段静态文本（color 为 false 时原样输出 text）。
void termPrintStyled(FILE* out, bool color, const char* code, const char* text);

#ifdef __cplusplus
}
#endif

#endif
