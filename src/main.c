#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "source.h"
#include "tool/debug.h"
#include "tool/diag.h"

static bool readFile(diag* d, const char* path, const char** outBytes,
                     uint32_t* outLen) {
  FILE* fp = fopen(path, "rb");
  if (fp == nullptr) {
    diagReport(d, DIAG_ERROR, "无法打开文件 '%s': %s", path, strerror(errno));
    return false;
  }

  fseek(fp, 0, SEEK_END);
  long size = ftell(fp);
  if (size < 0 || size > UINT32_MAX) {
    fclose(fp);
    diagReport(d, DIAG_ERROR, "无法读取文件 '%s'", path);
    return false;
  }

  rewind(fp);
  char* buf = "";
  if (size > 0) {
    buf = malloc((size_t)size);
    if (buf == nullptr) CYLY_ICE("内存不足");
  }
  size_t n = size > 0 ? fread(buf, 1, (size_t)size, fp) : 0;
  bool ok = n == (size_t)size && ferror(fp) == 0;
  fclose(fp);

  if (!ok) {
    if (size > 0) free(buf);
    diagReport(d, DIAG_ERROR, "读取文件 '%s' 失败", path);
    return false;
  }

  *outBytes = buf;
  *outLen = (uint32_t)size;
  return true;
}

int main(int argc, char* argv[]) {
  sourceMap sources = {};
  diag d = {};

  if (argc < 2) {
    diagReport(&d, DIAG_ERROR, "用法：cyly <file>...");
  } else {
    for (int i = 1; i < argc; i++) {
      if (sourceMapFind(&sources, argv[i]) != FILE_ID_INVALID) continue;
      const char* bytes = nullptr;
      uint32_t len = 0;
      if (readFile(&d, argv[i], &bytes, &len)) {
        (void)sourceMapAdd(&sources, &d, argv[i], bytes, len);
      }
    }
  }

  return d.errorCount > 0 ? 1 : 0;
}
