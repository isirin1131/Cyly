#include "source.h"

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

ExitCode readSource(const char* path, char** outBuffer, size_t* outLength,
                    Diag* diag) {
  CYLY_ASSERT(path != NULL && outBuffer != NULL && outLength != NULL);

  ExitCode status = EXIT_OK;
  const char* message = NULL;
  int systemError = 0;
  size_t nulLine = 0;
  size_t nulColumn = 0;
  char* buffer = NULL;
  size_t bytesRead = 0;
  *outBuffer = NULL;
  *outLength = 0;

  // 必须用 "rb"：Windows 的文本模式会改写 CRLF，导致 ftell 与 fread 的结果不一致。
  errno = 0;
  FILE* file = fopen(path, "rb");
  if (file == NULL) {
    diagFile(diag, DIAG_ERROR, path, errno, "无法打开源文件");
    return EXIT_IO;
  }

  errno = 0;
  if (fseek(file, 0, SEEK_END) != 0) {
    status = EXIT_IO;
    message = "无法定位源文件";
    systemError = errno;
    goto done;
  }
  errno = 0;
  long size = ftell(file);
  if (size < 0) {
    status = EXIT_IO;
    message = "无法取得源文件大小";
    systemError = errno;
    goto done;
  }
  // 转换到 size_t 和为结尾补零前，先检查可表示范围。
  if ((uintmax_t)size >= (uintmax_t)SIZE_MAX) {
    status = EXIT_RESOURCE;
    message = "源文件过大，无法放入源码缓冲区";
    goto done;
  }
  errno = 0;
  if (fseek(file, 0, SEEK_SET) != 0) {
    status = EXIT_IO;
    message = "无法定位源文件";
    systemError = errno;
    goto done;
  }

  buffer = malloc((size_t)size + 1);
  if (buffer == NULL) {
    status = EXIT_RESOURCE;
    message = "内存不足";
    goto done;
  }
  errno = 0;
  bytesRead = fread(buffer, 1, (size_t)size, file);
  if (bytesRead != (size_t)size || ferror(file)) {
    status = EXIT_IO;
    message = "未能完整读取源文件";
    systemError = errno;
    goto done;
  }
  buffer[bytesRead] = '\0';

  // scanner 以 '\0' 判断结束，文件中间的 NUL 会让代码被悄悄截断，必须拒绝。
  const char* nul = memchr(buffer, '\0', bytesRead);
  if (nul != NULL) {
    status = EXIT_SOURCE;
    message = "源文件包含实际 NUL 字节";
    nulLine = 1;
    nulColumn = 1;
    const char* p = buffer;
    if (bytesRead >= 3 && memcmp(p, "\xEF\xBB\xBF", 3) == 0) p += 3;
    for (; p < nul; p++) {
      if (*p == '\n') {
        nulLine++;
        nulColumn = 1;
      } else {
        nulColumn++;
      }
    }
  }

done:
  // 清理时不覆盖此前的错误及其 errno。
  errno = 0;
  if (fclose(file) != 0 && status == EXIT_OK) {
    status = EXIT_IO;
    message = "无法关闭源文件";
    systemError = errno;
  }
  if (status != EXIT_OK) {
    free(buffer);
    if (nulLine != 0) {
      DiagLoc loc = {.path = path, .line = nulLine, .column = nulColumn};
      diagAt(diag, DIAG_ERROR, loc, "%s", message);
    } else {
      diagFile(diag, DIAG_ERROR, path, systemError, "%s", message);
    }
    return status;
  }
  *outBuffer = buffer;
  *outLength = bytesRead;
  return EXIT_OK;
}
