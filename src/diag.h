#ifndef Cyly_diag_h
#define Cyly_diag_h

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

// 沿用 sysexits.h 的退出码约定。
typedef enum {
  EXIT_OK = 0,
  EXIT_USAGE = 64,
  EXIT_SOURCE = 65,
  EXIT_RESOURCE = 70,
  EXIT_IO = 74,
} ExitCode;

typedef enum {
  DIAG_ERROR,
  DIAG_WARNING,
  DIAG_NOTE,
} DiagLevel;

typedef struct {
  const char* path;   // 文件路径（须非 NULL）。
  const char* source; // 完整源码，以 '\0' 结尾；为 NULL 时不打印源码片段。
  size_t line;        // 从 1 开始的行号；0 表示无源码位置。
  size_t column;      // 从 1 开始的字节列（不含开头 UTF-8 BOM）；0 表示省略。
  size_t length;      // 高亮字节长度；0 表示单个 '^'。
} DiagLoc;

typedef struct {
  FILE* out;
  bool color; // diagInit 会自动检测终端能力，也可手动改写。
  size_t errorCount;
  size_t warningCount;
} Diag;

#if defined(__GNUC__) || defined(__clang__)
#define CYLY_PRINTF(fmt, args) __attribute__((format(printf, fmt, args)))
#else
#define CYLY_PRINTF(fmt, args)
#endif

#ifdef __cplusplus
extern "C" {
#endif

// 初始化诊断输出器；diag 与 out 均须非 NULL。
void diagInit(Diag* diag, FILE* out);

// 检查输出流是否适合启用 ANSI 彩色（考虑 TTY、NO_COLOR、TERM 与 Windows 控制台）。
bool diagSupportsColor(FILE* out);

// 无文件位置：cyly: <level>: <message>
void diagReport(Diag* diag, DiagLevel level, const char* fmt, ...)
    CYLY_PRINTF(3, 4);

// 文件级诊断：<path>: <level>: <message>[: <strerror(systemError)>]
// systemError 为 0 时省略系统错误详情。
void diagFile(Diag* diag, DiagLevel level, const char* path, int systemError,
              const char* fmt, ...) CYLY_PRINTF(5, 6);

// 源码位置诊断：<path>[:line[:column]]: <level>: <message>
// 当 loc.source 非 NULL 且 line、column 均大于 0 时，打印所在行并用 ^ / ~ 标出范围。
void diagAt(Diag* diag, DiagLevel level, DiagLoc loc, const char* fmt, ...)
    CYLY_PRINTF(4, 5);

#ifdef __cplusplus
}
#endif

#endif
