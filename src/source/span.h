#ifndef Cyly_source_span_h
#define Cyly_source_span_h

#include <stdint.h>

// 源码位置区间值类型（头文件零内部依赖）：
//   Token、AST 节点与诊断条目统一只持有 12 字节 Span，
//   无需拉入 SourceMap 或文件 I/O 头文件。

// 源文件编号：从 1 开始递增，0（FILE_ID_INVALID）保留表示无源码位置。
typedef uint32_t FileId;
[[maybe_unused]] static constexpr FileId FILE_ID_INVALID = 0;

// 源码中的连续字节区间（热路径值类型）。
typedef struct {
  FileId file;     // 所属源文件编号；FILE_ID_INVALID 表示无效位置。
  uint32_t offset; // 相对文件原始缓冲区起点的 0-based 字节偏移。
  uint32_t length; // 字节长度；0 表示点位置（如 EOF 或缺符号处）。
} Span;

#ifdef __cplusplus
extern "C" {
#endif

// 合并同一源文件内的两个 Span 为最小覆盖区间；任一方无效时返回另一方。
[[nodiscard]] Span spanMerge(Span a, Span b);

#ifdef __cplusplus
}
#endif

#endif
