#include "source/load.h"

#include <errno.h>
#include <stdckdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "source/internal.h"
#include "tool/debug.h"

bool sourceMapLoadFile(SourceMap* map, const char* path, FileId* outId,
                       SourceError* outErr) {
  CYLY_ASSERT(map != nullptr && path != nullptr && outId != nullptr);

  *outId = FILE_ID_INVALID;
  SourceError err = {.status = SOURCE_OK};
  char* buffer = nullptr;
  size_t bytesRead = 0;

  // 必须用 "rb"：Windows 文本模式会改写 CRLF，导致 ftell 与 fread 的字节数不一致。
  errno = 0;
  FILE* file = fopen(path, "rb");
  if (file == nullptr) {
    sourceWriteError(outErr, (SourceError){
                                 .status = SOURCE_IO_ERROR,
                                 .systemError = errno,
                                 .message = "无法打开源文件",
                             });
    return false;
  }

  errno = 0;
  if (fseek(file, 0, SEEK_END) != 0) {
    err = (SourceError){
        .status = SOURCE_IO_ERROR,
        .systemError = errno,
        .message = "无法定位源文件",
    };
    goto closeFile;
  }
  errno = 0;
  long size = ftell(file);
  if (size < 0) {
    err = (SourceError){
        .status = SOURCE_IO_ERROR,
        .systemError = errno,
        .message = "无法取得源文件大小",
    };
    goto closeFile;
  }

  // 检查文件大小不超过 Span 可表达上限，且为结尾 '\0' 加 1 不溢出 size_t。
  size_t allocSize = 0;
  if (ckd_add(&allocSize, size, 1) || allocSize - 1 > SOURCE_MAX_BYTES) {
    err = (SourceError){
        .status = SOURCE_TOO_LARGE,
        .message = "源文件过大，无法放入源码缓冲区",
    };
    goto closeFile;
  }
  size_t fileSize = allocSize - 1;

  errno = 0;
  if (fseek(file, 0, SEEK_SET) != 0) {
    err = (SourceError){
        .status = SOURCE_IO_ERROR,
        .systemError = errno,
        .message = "无法定位源文件",
    };
    goto closeFile;
  }

  buffer = malloc(allocSize);
  if (buffer == nullptr) {
    err = (SourceError){.status = SOURCE_OOM, .message = "内存不足"};
    goto closeFile;
  }
  errno = 0;
  bytesRead = fread(buffer, 1, fileSize, file);
  if (bytesRead != fileSize || ferror(file)) {
    err = (SourceError){
        .status = SOURCE_IO_ERROR,
        .systemError = errno,
        .message = "未能完整读取源文件",
    };
    goto closeFile;
  }
  buffer[bytesRead] = '\0';

closeFile:
  // 关闭文件时不得覆盖此前操作已记录的错误和 errno。
  errno = 0;
  if (fclose(file) != 0 && err.status == SOURCE_OK) {
    err = (SourceError){
        .status = SOURCE_IO_ERROR,
        .systemError = errno,
        .message = "无法关闭源文件",
    };
  }
  if (err.status != SOURCE_OK) {
    free(buffer);
    sourceWriteError(outErr, err);
    return false;
  }

  // 文件内容校验（禁止 NUL）与行表构建统一由 SourceMap 接管完成。
  if (!sourceMapAdoptBuffer(map, path, buffer, bytesRead, outId, outErr)) {
    free(buffer);
    return false;
  }
  return true;
}
