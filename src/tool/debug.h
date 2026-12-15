#ifndef Cyly_tool_debug_h
#define Cyly_tool_debug_h

// 编译器开发期与运行期内部不变量调试设施（零其他模块依赖）：
//   - CYLY_PRINTF(fmt, args)：为变参函数启用编译期 -Wformat 检查；
//   - CYLY_ICE(...)：编译器内部错误，debug 与 release 均保留，打印现场后 abort()；
//   - CYLY_ASSERT(cond)：调试期不变量断言，受 CYLY_DEBUG 开关控制（release 默认关闭）。

// 探测 GCC / Clang 的 [[gnu::format]] 属性；不支持时退化为空宏。
// 拆分内外层 #if 并使用 #elif defined，避免老编译器语法报错并兼容 C++20。
#if defined(__cplusplus) && defined(__has_cpp_attribute)
#if __has_cpp_attribute(gnu::format)
#define CYLY_PRINTF(fmt, args) [[gnu::format(printf, fmt, args)]]
#endif
#elif !defined(__cplusplus) && defined(__has_c_attribute)
#if __has_c_attribute(gnu::format)
#define CYLY_PRINTF(fmt, args) [[gnu::format(printf, fmt, args)]]
#endif
#endif
#ifndef CYLY_PRINTF
#define CYLY_PRINTF(fmt, args)
#endif

#ifdef __cplusplus
extern "C" {
#endif

// 编译器内部错误底函数：向 stderr 输出纯文本源码位置与原因后 abort()。
// 刻意不引入额外状态或系统调用，确保在内存耗尽或状态损坏时仍能可靠输出。
[[noreturn]] CYLY_PRINTF(3, 4)
void cylyInternalError(const char* file, int line, const char* fmt, ...);

#ifdef __cplusplus
}
#endif

// 调试断言开关：未显式指定时跟随 NDEBUG（release 构建下关闭 CYLY_ASSERT）。
// 可在编译命令中传 -DCYLY_DEBUG=1 或 -DCYLY_DEBUG=0 手动覆盖。
#ifndef CYLY_DEBUG
#ifdef NDEBUG
#define CYLY_DEBUG 0
#else
#define CYLY_DEBUG 1
#endif
#endif

// 编译器内部错误（debug 与 release 均保留），在调用点展开以捕获真实位置。
#define CYLY_ICE(...) \
  cylyInternalError(__FILE__, __LINE__, __VA_ARGS__)

// 调试期不变量断言：release 下用 if (false) 保留编译期类型检查但不求值。
#if CYLY_DEBUG
#define CYLY_ASSERT(cond)                                                 \
  do {                                                                    \
    if (!(cond)) {                                                        \
      cylyInternalError(__FILE__, __LINE__, "断言失败：%s", #cond);       \
    }                                                                     \
  } while (0)
#else
#define CYLY_ASSERT(cond) \
  do {                    \
    if (false) {          \
      (void)(cond);       \
    }                     \
  } while (0)
#endif

#endif
