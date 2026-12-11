#ifndef Cyly_source_load_h
#define Cyly_source_load_h

#include "source/source.h"

// 源码磁盘文件加载边界：将 OS 文件读写与纯内存 SourceMap 分离。

#ifdef __cplusplus
extern "C" {
#endif

// 以二进制模式读取整个磁盘文件，拒绝超限或含 NUL 字节文件，并构建行表注册进 map。
// map、path、outId 均须非 nullptr；outErr 可为 nullptr。
// 成功返回 true 并写入 *outId；失败返回 false、重置 *outId = FILE_ID_INVALID，
// 若 outErr 非 nullptr 则填入首个错误详情（保留对应 errno，不泄露内存）。
[[nodiscard]] bool sourceMapLoadFile(SourceMap* map, const char* path,
                                     FileId* outId, SourceError* outErr);

#ifdef __cplusplus
}
#endif

#endif
