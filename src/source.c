#include "source.h"

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static SourceError ioError(const char* message, int systemError) {
  return (SourceError){
      .status = SOURCE_IO_ERROR,
      .message = message,
      .systemError = systemError,
  };
}

static SourceError resourceError(const char* message) {
  return (SourceError){
      .status = SOURCE_RESOURCE_ERROR,
      .message = message,
  };
}

SourceError readSource(const char* path, char** outBuffer, size_t* outLength) {
  SourceError error = {.status = SOURCE_OK};
  char* buffer = NULL;
  size_t bytesRead = 0;
  *outBuffer = NULL;
  *outLength = 0;

  // 必须用 "rb"：Windows 的文本模式会改写 CRLF，导致 ftell 与 fread 的结果不一致。
  errno = 0;
  FILE* file = fopen(path, "rb");
  if (file == NULL) {
    return ioError("无法打开源文件", errno);
  }

  errno = 0;
  if (fseek(file, 0, SEEK_END) != 0) {
    error = ioError("无法定位源文件", errno);
    goto done;
  }
  errno = 0;
  long size = ftell(file);
  if (size < 0) {
    error = ioError("无法取得源文件大小", errno);
    goto done;
  }
  // 转换到 size_t 和为结尾补零前，先检查可表示范围。
  if ((uintmax_t)size >= (uintmax_t)SIZE_MAX) {
    error = resourceError("源文件过大，无法放入源码缓冲区");
    goto done;
  }
  errno = 0;
  if (fseek(file, 0, SEEK_SET) != 0) {
    error = ioError("无法定位源文件", errno);
    goto done;
  }

  buffer = malloc((size_t)size + 1);
  if (buffer == NULL) {
    error = resourceError("内存不足");
    goto done;
  }
  errno = 0;
  bytesRead = fread(buffer, 1, (size_t)size, file);
  if (bytesRead != (size_t)size || ferror(file)) {
    error = ioError("未能完整读取源文件", errno);
    goto done;
  }
  buffer[bytesRead] = '\0';

  // scanner 以 '\0' 判断结束，文件中间的 NUL 会让代码被悄悄截断，必须拒绝。
  const char* nul = memchr(buffer, '\0', bytesRead);
  if (nul != NULL) {
    error.status = SOURCE_HAS_NUL;
    error.message = "源文件包含实际 NUL 字节";
    error.line = 1;
    error.column = 1;
    const char* p = buffer;
    if (bytesRead >= 3 && memcmp(p, "\xEF\xBB\xBF", 3) == 0) p += 3;
    for (; p < nul; p++) {
      if (*p == '\n') {
        error.line++;
        error.column = 1;
      } else {
        error.column++;
      }
    }
  }

done:
  // 清理时不覆盖此前的错误及其 errno。
  errno = 0;
  if (fclose(file) != 0 && error.status == SOURCE_OK) {
    error = ioError("无法关闭源文件", errno);
  }
  if (error.status != SOURCE_OK) {
    free(buffer);
    return error;
  }
  *outBuffer = buffer;
  *outLength = bytesRead;
  return error;
}
