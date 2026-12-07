#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "source.h"

static int failures = 0;

#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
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

static void readStream(FILE* f, char* buf, size_t cap) {
  CHECK(fseek(f, 0, SEEK_SET) == 0);
  size_t n = fread(buf, 1, cap - 1, f);
  buf[n] = '\0';
}

int main(void) {
  const char* path = "source_test_tmp.cy";
  const char* valid[] = {"", "\xEF\xBB\xBFvar a;\r\nprint a;\r\n", "\"a\\0b\""};
  for (size_t i = 0; i < sizeof(valid) / sizeof(valid[0]); i++) {
    if (!writeFile(path, valid[i], strlen(valid[i]))) continue;
    FILE* out = tmpfile();
    if (out == NULL) return 1;
    Diag diag;
    diagInit(&diag, out);
    char* buffer = NULL;
    size_t length = 0;
    ExitCode rc = readSource(path, &buffer, &length, &diag);
    CHECK(rc == EXIT_OK && !diagHasErrors(&diag) && ftell(out) == 0);
    if (rc == EXIT_OK) {
      CHECK(length == strlen(valid[i]));
      CHECK(memcmp(buffer, valid[i], length) == 0);
      CHECK(buffer[length] == '\0');
      free(buffer);
    }
    CHECK(fclose(out) == 0);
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
    FILE* out = tmpfile();
    if (out == NULL) return 1;
    Diag diag;
    diagInit(&diag, out);
    char sentinel = 0;
    char* buffer = &sentinel;
    size_t length = 123;
    errno = ERANGE; // 旧 errno 不得混入本次错误。
    ExitCode rc = readSource(path, &buffer, &length, &diag);
    CHECK(rc == EXIT_SOURCE && diag.errorCount == 1);
    CHECK(buffer == NULL && length == 0);

    char actual[512];
    char expected[512];
    readStream(out, actual, sizeof(actual));
    snprintf(expected, sizeof(expected),
             "%s:%zu:%zu: error: 源文件包含实际 NUL 字节\n",
             path, invalid[i].line, invalid[i].column);
    CHECK(strcmp(actual, expected) == 0);
    CHECK(fclose(out) == 0);
  }

  CHECK(remove(path) == 0);
  char sentinel = 0;
  char* buffer = &sentinel;
  size_t length = 123;
  // diag 为 NULL 时静默返回错误码，且保留系统 errno。
  CHECK(readSource(path, &buffer, &length, NULL) == EXIT_IO);
  int openErrno = errno;
  CHECK(buffer == NULL && length == 0);

  FILE* out = tmpfile();
  if (out == NULL) return 1;
  Diag diag;
  diagInit(&diag, out);
  buffer = &sentinel;
  length = 123;
  CHECK(readSource(path, &buffer, &length, &diag) == EXIT_IO);
  CHECK(diag.errorCount == 1 && buffer == NULL && length == 0);
  char actual[512];
  char expected[512];
  readStream(out, actual, sizeof(actual));
  if (openErrno != 0) {
    snprintf(expected, sizeof(expected), "%s: error: 无法打开源文件: %s\n",
             path, strerror(openErrno));
  } else {
    snprintf(expected, sizeof(expected), "%s: error: 无法打开源文件\n", path);
  }
  CHECK(strcmp(actual, expected) == 0);
  CHECK(fclose(out) == 0);

  return failures ? 1 : 0;
}
