#ifndef Cyly_source_h
#define Cyly_source_h

#include <stddef.h>

#include "diag/diag.h"

#ifdef __cplusplus
extern "C" {
#endif

// 以二进制模式原样读取整个文件，并在末尾补 '\0'。不会改写任何字节。
// path、outBuffer、outLength 须非 NULL；diag 可为 NULL（静默）。
// 成功返回 EXIT_OK，*outBuffer 由调用者 free()。
// 失败时向 diag 报告具体操作与系统原因（保留首个错误的 errno），
// 重置 *outBuffer = NULL、*outLength = 0，并返回 EXIT_IO / EXIT_RESOURCE / EXIT_SOURCE。
ExitCode readSource(const char* path, char** outBuffer, size_t* outLength,
                    Diag* diag);

#ifdef __cplusplus
}
#endif

#endif
