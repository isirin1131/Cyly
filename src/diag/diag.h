#ifndef Cyly_diag_h
#define Cyly_diag_h

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

// 错误处理约定：
//   1. 可恢复错误：函数接收 Diag*，出错处就地调 diagReport / diagFile / diagAt，
//      返回 bool、TOKEN_ERROR 或 ExitCode；diag 为 NULL 时静默跳过输出。
//   2. 不可恢复环境错误（含 OOM）：调 fatalError / fatalOom，向 stderr 打印后退出
//      （readSource 保留可恢复的 ExitCode 返回，方便释放资源与单测）。
//   3. 编译器内部 bug：调 CYLY_ICE / CYLY_UNREACHABLE / CYLY_ASSERT，
//      向 stderr 打印源码位置后 abort()，方便 gdb 直接断在现场。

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

#if defined(__cplusplus)
#define CYLY_NORETURN [[noreturn]]
#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
#define CYLY_NORETURN _Noreturn
#elif defined(__GNUC__) || defined(__clang__)
#define CYLY_NORETURN __attribute__((noreturn))
#elif defined(_MSC_VER)
#define CYLY_NORETURN __declspec(noreturn)
#else
#define CYLY_NORETURN
#endif

#ifdef __cplusplus
extern "C" {
#endif

// 初始化诊断输出器；diag 与 out 均须非 NULL。
void diagInit(Diag* diag, FILE* out);

// diag 为 NULL 时返回 false。
bool diagHasErrors(const Diag* diag);

// 无文件位置：cyly: <level>: <message>（diag 为 NULL 时忽略）。
void diagReport(Diag* diag, DiagLevel level, const char* fmt, ...)
    CYLY_PRINTF(3, 4);

// 文件级诊断：<path>: <level>: <message>[: <strerror(systemError)>]
// systemError 为 0 时省略系统错误详情；diag 为 NULL 时忽略。
void diagFile(Diag* diag, DiagLevel level, const char* path, int systemError,
              const char* fmt, ...) CYLY_PRINTF(5, 6);

// 源码位置诊断：<path>[:line[:column]]: <level>: <message>
// 当 loc.source 非 NULL 且 line、column 均大于 0 时，打印所在行并用 ^ / ~ 标出范围。
// diag 为 NULL 时忽略。
void diagAt(Diag* diag, DiagLevel level, DiagLoc loc, const char* fmt, ...)
    CYLY_PRINTF(4, 5);

// 不可恢复环境错误：向 stderr 打印 cyly: fatal: <message> 后以 code 退出。
CYLY_NORETURN void fatalError(ExitCode code, const char* fmt, ...)
    CYLY_PRINTF(2, 3);

// 内存不足快捷入口：向 stderr 打印 cyly: fatal: 内存不足 后以 EXIT_RESOURCE 退出。
CYLY_NORETURN void fatalOom(void);

// 编译器内部错误：向 stderr 打印 cyly: internal error: <file>:<line>: <message> 后 abort()。
CYLY_NORETURN void internalError(const char* file, int line,
                                 const char* fmt, ...) CYLY_PRINTF(3, 4);

#ifdef __cplusplus
}
#endif

#define CYLY_ICE(...) \
  internalError(__FILE__, __LINE__, __VA_ARGS__)

#define CYLY_UNREACHABLE() \
  internalError(__FILE__, __LINE__, "执行到不可达分支")

#define CYLY_ASSERT(cond)                                             \
  do {                                                                \
    if (!(cond)) {                                                    \
      internalError(__FILE__, __LINE__, "断言失败：%s", #cond);       \
    }                                                                 \
  } while (0)

#endif
