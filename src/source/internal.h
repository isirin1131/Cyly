#ifndef Cyly_source_internal_h
#define Cyly_source_internal_h

// source 模块内部头文件，供 source.c 与 load.c 共享缓冲区接管接口。

#include "source/source.h"

static inline void sourceWriteError(SourceError* outErr, SourceError err) {
  if (outErr != nullptr) *outErr = err;
}

// 校验已读入内存的源码缓冲（上限与 NUL 检查）并建表登记到 map。
// data 须以 '\0' 结尾且由 malloc 分配；成功时 map 接管 data 所有权，
// 失败时不释放 data，由调用方统一清理。
[[nodiscard]] bool sourceMapAdoptBuffer(SourceMap* map, const char* path,
                                        char* data, size_t length,
                                        FileId* outId, SourceError* outErr);

#endif
