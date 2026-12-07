#ifndef Cyly_source_h
#define Cyly_source_h

#include <stddef.h>

typedef enum {
  SOURCE_OK,
  SOURCE_IO_ERROR,       // 打开、定位、读取或关闭失败
  SOURCE_RESOURCE_ERROR, // 文件过大或内存不足
  SOURCE_HAS_NUL,        // 文件包含实际 NUL 字节
} SourceStatus;

typedef struct {
  SourceStatus status;
  const char* message; // 静态错误说明；SOURCE_OK 时为 NULL。
  size_t line;         // 仅 SOURCE_HAS_NUL 有值，从 1 开始；其余为 0。
  size_t column;       // 从 1 开始的字节列；开头的 UTF-8 BOM 不计入列号。
  int systemError;     // 失败操作当时的 errno；0 表示没有系统错误详情。
} SourceError;

#ifdef __cplusplus
extern "C" {
#endif

// 以二进制模式原样读取整个文件，并在末尾补 '\0'。不会改写任何字节。
// 参数均须非 NULL；成功返回 SOURCE_OK，*outBuffer 由调用者 free()。
// 失败时 *outBuffer 为 NULL、*outLength 为 0，并保留具体说明与系统原因。
SourceError readSource(const char* path, char** outBuffer, size_t* outLength);

#ifdef __cplusplus
}
#endif

#endif
