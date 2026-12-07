#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "source.h"

static int failures = 0;

#define CHECK(cond)                                                      \
  do {                                                                 \
    if (!(cond)) {                                                     \
      fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__,   \
              #cond);                                                  \
      failures++;                                                      \
    }                                                                  \
  } while (0)

static int writeFile(const char* path, const char* data, size_t len) {
  FILE* file = fopen(path, "wb");
  CHECK(file != NULL);
  if (file == NULL) return 0;
  size_t written = fwrite(data, 1, len, file);
  int closed = fclose(file);
  CHECK(written == len && closed == 0);
  return written == len && closed == 0;
}

int main(void) {
  const char* path = "source_test_tmp.cy";
  const char* valid[] = {"", "\xEF\xBB\xBFvar a;\r\nprint a;\r\n", "\"a\\0b\""};
  for (size_t i = 0; i < sizeof(valid) / sizeof(valid[0]); i++) {
    if (!writeFile(path, valid[i], strlen(valid[i]))) continue;
    char* buffer = NULL;
    size_t length = 0;
    SourceError error = readSource(path, &buffer, &length);
    CHECK(error.status == SOURCE_OK && error.message == NULL);
    CHECK(error.systemError == 0);
    if (error.status == SOURCE_OK) {
      CHECK(length == strlen(valid[i]));
      CHECK(memcmp(buffer, valid[i], length) == 0);
      CHECK(buffer[length] == '\0');
      free(buffer);
    }
  }

  struct {
    const char* text;
    size_t length;
    size_t line;
    size_t column;
  } invalid[] = {
    {"\0x", 2, 1, 1},
    {"x\0y", 3, 1, 2},
    {"x\0", 2, 1, 2},
    {"\xEF\xBB\xBF\0", 4, 1, 1},
    {"\xEF\xBB\xBFx\r\ny\0", 8, 2, 2},
    {"\xFF\xFEv\0a\0r\0", 8, 1, 4},
    {"// comment\0", 11, 1, 11},
    {"\"a\0b\"", 5, 1, 3},
  };
  for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); i++) {
    if (!writeFile(path, invalid[i].text, invalid[i].length)) continue;
    char sentinel = 0;
    char* buffer = &sentinel;
    size_t length = 123;
    errno = ERANGE; // 旧 errno 不得混入本次错误。
    SourceError error = readSource(path, &buffer, &length);
    CHECK(error.status == SOURCE_HAS_NUL);
    CHECK(error.message != NULL &&
          strcmp(error.message, "源文件包含实际 NUL 字节") == 0);
    CHECK(error.systemError == 0);
    CHECK(error.line == invalid[i].line && error.column == invalid[i].column);
    CHECK(buffer == NULL && length == 0);
  }

  CHECK(remove(path) == 0);
  char sentinel = 0;
  char* buffer = &sentinel;
  size_t length = 123;
  SourceError error = readSource(path, &buffer, &length);
  int openErrno = errno;
  CHECK(error.status == SOURCE_IO_ERROR);
  CHECK(error.message != NULL && strcmp(error.message, "无法打开源文件") == 0);
  CHECK(error.line == 0 && error.column == 0);
  CHECK(buffer == NULL && length == 0);
  // 系统支持 errno 时保留它，不要求所有 C 库提供相同错误编号。
  CHECK(error.systemError == openErrno);

  return failures ? 1 : 0;
}
