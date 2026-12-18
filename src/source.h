#ifndef Cyly_source_h
#define Cyly_source_h

#include <stdint.h>

#include "tool/diag.h"

// 多文件源码存储、文件级格式校验与字节偏移 -> 行号映射：
//   - sourceMap 直接 `{}` 零初始化，一次性 CLI 进程退出时由系统统一回收内存；
//   - sourceMapAdd 一趟完成 UTF-8/BOM/NUL/孤立 CR 校验与行首偏移表构建；
//   - sourceDiag 面向词法/语法/语义层，按 sourceFileSpan 定位行号并打印 beginOffset 至行尾的片段。

typedef uint32_t fileId; // FILE_ID_INVALID（UINT32_MAX）表示无文件位置

[[maybe_unused]] static constexpr fileId FILE_ID_INVALID = UINT32_MAX;

// 单个文件内的半开字节区间 [beginOffset, endOffset)；供 token、AST 与诊断共用。
typedef struct {
  fileId file;
  uint32_t beginOffset;
  uint32_t endOffset;
} sourceFileSpan;

[[maybe_unused]] static constexpr sourceFileSpan SOURCE_SPAN_NONE = {
    FILE_ID_INVALID,
    0,
    0,
};

typedef struct {
  const char* name;     // 显示路径（以 '\0' 结尾）
  const char* bytes;    // 原始字节流（按 len 访问）
  uint32_t len;         // 字节长度
  uint32_t* lineStarts; // 各行首字节偏移（严格递增，lineStarts[0] == 0）
  uint32_t lineCount;   // 行数（>= 1）
} sourceFile;

typedef struct {
  sourceFile* files;
  uint32_t count;
  uint32_t cap;
} sourceMap;

#ifdef __cplusplus
extern "C" {
#endif

// 注册一份文件：记录 name 与 bytes[0..len)（由调用方保持有效），一趟完成文件级校验与行表构建，返回 fileId。
[[nodiscard]] fileId sourceMapAdd(sourceMap* map, diag* d, const char* name,
                                  const char* bytes, uint32_t len);

// 按 fileId 获取只读文件项（file 须有效；后续 sourceMapAdd 扩容后指针可能失效）。
[[nodiscard]] const sourceFile* sourceMapGet(const sourceMap* map, fileId file);

// 按路径查找已加载文件的 fileId；未找到返回 FILE_ID_INVALID（供多文件 import 去重）。
[[nodiscard]] fileId sourceMapFind(const sourceMap* map, const char* name);

// 二分查找字节偏移 offset（<= file->len）对应的 1 起算行号。
[[nodiscard]] uint32_t sourceFileLine(const sourceFile* file, uint32_t offset);

// 按 sourceFileSpan 报告诊断：打印行号及从 beginOffset 到行尾的片段。
CYLY_PRINTF(5, 6)
void sourceDiag(const sourceMap* map, diag* d, diagLevel level,
                sourceFileSpan span, const char* fmt, ...);

#ifdef __cplusplus
}
#endif

#endif
