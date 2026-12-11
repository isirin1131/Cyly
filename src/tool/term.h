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

// 检查输出流是否适合启用 ANSI 彩色（考虑 TTY、NO_COLOR、TERM 与 Windows 控制台）。
[[nodiscard]] bool termSupportsColor(FILE* out);

// color 为 true 时向 out 输出 ANSI 样式序列；为 false 时不输出。
void termBeginStyle(FILE* out, bool color, const char* code);
void termEndStyle(FILE* out, bool color);

// 以指定样式输出单段静态文本（color 为 false 时原样输出 text）。
void termPrintStyled(FILE* out, bool color, const char* code, const char* text);

#ifdef __cplusplus
}
#endif

#endif
