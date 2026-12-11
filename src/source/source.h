#ifndef Cyly_source_h
#define Cyly_source_h

#include <stddef.h>
#include <stdint.h>

#include "source/span.h"

// 纯内存源码仓库与行表索引（不含磁盘 I/O；文件加载见 "source/load.h"）：
//   1. SourceMap 统一管理一次编译会话中的全部源文件及其原始字节缓冲；
//   2. 登记时预建行首偏移表，按需提供 O(log L) 坐标查询（SourcePos）
//      与 O(1) 单行视图切片（SourceLine）。

// 单文件长度上限：留出 1 字节给末尾 '\0'，确保 offset、length 与行表项不溢出 uint32_t。
[[maybe_unused]] static constexpr size_t SOURCE_MAX_BYTES = (size_t)UINT32_MAX - 1;

// 源码登记与加载结果分类（纯源码域语义，不绑定 CLI 进程退出码）。
typedef enum : uint8_t {
  SOURCE_OK = 0,
  SOURCE_IO_ERROR,  // 打开、定位、读取或关闭文件失败（详见 systemError）。
  SOURCE_TOO_LARGE, // 文件体积超出 Span 可表达上限。
  SOURCE_OOM,       // 分配源码缓冲、路径或行表内存失败。
  SOURCE_NUL_BYTE,  // 源文件包含实际 NUL 字节（详见 line / column）。
} SourceStatus;

// 源码登记或加载失败的错误描述，由上层决定如何报告及映射进程退出码。
typedef struct {
  SourceStatus status; // SOURCE_OK 或具体失败原因。
  int systemError;     // SOURCE_IO_ERROR 时的 errno（无系统错误时为 0）。
  size_t line;         // SOURCE_NUL_BYTE 时的 1-based 行号（其余错误为 0）。
  size_t column;       // SOURCE_NUL_BYTE 时的 1-based 字节列（不含开头 BOM；其余为 0）。
  const char* message; // 静态错误描述（成功时为 nullptr）。
} SourceError;

// 源码中的 1-based 行列坐标（由字节偏移经行表二分求得，不含开头 UTF-8 BOM）。
typedef struct {
  size_t line;   // 1-based 行号（无效文件时为 0）。
  size_t column; // 1-based 字节列（不含开头 BOM；无效文件时为 0）。
} SourcePos;

// 单行源码的只读字节视图（已跳过开头 BOM，不含行尾 \n 与 CRLF 中的 \r）。
typedef struct {
  const char* start; // 行首字节指针（无效行号时为 nullptr）。
  size_t length;     // 行字节长度。
} SourceLine;

// 单份已登记的源文件：拥有原始字节、路径副本与预建行首偏移表。
typedef struct SourceFile {
  FileId id;              // 在所属 SourceMap 中的 1-based 编号。
  char* path;             // 拥有的路径字符串副本（以 '\0' 结尾）。
  char* data;             // 拥有的完整原文（末尾补 '\0'，保留原始字节）。
  uint32_t length;        // 原文字节数（不含末尾 '\0'）。
  uint32_t contentOffset; // 跳过开头 UTF-8 BOM 后的起始偏移（0 或 3）。
  uint32_t* lineOffsets;  // 各行在 data 中的起始字节偏移；lineOffsets[0] == contentOffset。
  uint32_t lineCount;     // 总行数（至少为 1）。
} SourceFile;

// 源文件集合（支持单文件与未来的多模块编译）。
typedef struct SourceMap {
  SourceFile* files;
  uint32_t count;
  uint32_t capacity;
} SourceMap;

#ifdef __cplusplus
extern "C" {
#endif

// 初始化空的 SourceMap；map 须非 nullptr。
void sourceMapInit(SourceMap* map);

// 释放 SourceMap 及其拥有的全部文件缓冲、路径与行表，并重置为空状态。
void sourceMapFree(SourceMap* map);

// 将内存中的源码拷贝注册进 map（用于测试或交互输入），检查超限与 NUL 并构建行表。
// path 为 nullptr 时使用 "<input>"；data 在 length == 0 时可为 nullptr。
[[nodiscard]] bool sourceMapAddMemory(SourceMap* map, const char* path,
                                      const char* data, size_t length,
                                      FileId* outId, SourceError* outErr);

// 按 FileId 获取只读 SourceFile 指针；map 为 nullptr 或 id 无效时返回 nullptr。
[[nodiscard]] const SourceFile* sourceMapGet(const SourceMap* map, FileId id);

// 返回 span 指向的原始文本起点；span 无效或越界时返回 nullptr。
[[nodiscard]] const char* sourceSpanText(const SourceMap* map, Span span);

// 在预建行表上二分查找，将字节偏移解析为 1-based 行列坐标（O(log L)）。
// 偏移自动钳制在跳过开头 BOM 后的 [contentOffset, length] 内；file 无效时返回 {0, 0}。
[[nodiscard]] SourcePos sourceFilePos(const SourceFile* file, uint32_t offset);

// 按 1-based 行号 O(1) 获取该行的只读字节切片（不含行尾 \n 与 CRLF 的 \r）。
// file 为 nullptr 或 line 超出 [1, file->lineCount] 时返回 {nullptr, 0}。
[[nodiscard]] SourceLine sourceFileLine(const SourceFile* file, size_t line);

#ifdef __cplusplus
}
#endif

#endif
