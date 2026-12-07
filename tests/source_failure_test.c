// 在独立测试中替换系统调用，检查真实文件难以稳定触发的失败和清理路径。
// 生产接口不引入测试用的分配器或 I/O 回调。
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "source.h"

enum Failure {
  FAIL_OPEN, FAIL_SEEK_END, FAIL_SIZE, FAIL_SEEK_START,
  FAIL_ALLOCATE, FAIL_SHORT_READ, FAIL_READ, FAIL_CLOSE,
};

static enum Failure failure;
static int closed;
static int allocated;
static int readFailed;

static FILE* testOpen(const char* path, const char* mode) {
  if (failure == FAIL_OPEN) { errno = EDOM; return NULL; }
  return fopen(path, mode);
}

static int testSeek(FILE* file, long offset, int origin) {
  if ((failure == FAIL_SEEK_END && origin == SEEK_END) ||
      (failure == FAIL_SEEK_START && origin == SEEK_SET)) {
    errno = EDOM;
    return -1;
  }
  return fseek(file, offset, origin);
}

static long testTell(FILE* file) {
  if (failure == FAIL_SIZE) { errno = EDOM; return -1; }
  return ftell(file);
}

static void* testAllocate(size_t size) {
  if (failure == FAIL_ALLOCATE) return NULL;
  void* memory = malloc(size);
  if (memory != NULL) allocated++;
  return memory;
}

static void testFree(void* memory) {
  if (memory != NULL) allocated--;
  free(memory);
}

static size_t testRead(void* buffer, size_t size, size_t count, FILE* file) {
  if (failure == FAIL_READ) {
    errno = EDOM;
    readFailed = 1;
    return 0;
  }
  if (failure == FAIL_SHORT_READ) return fread(buffer, size, count - 1, file);
  return fread(buffer, size, count, file);
}

static int testReadError(FILE* file) { return readFailed || ferror(file); }

static int testClose(FILE* file) {
  closed++;
  int result = fclose(file);
  // 清理本身也失败时，应保留先前操作的 EDOM 或短读的无详情状态。
  errno = ERANGE;
  return result == 0 ? EOF : result;
}

#define fopen testOpen
#define fseek testSeek
#define ftell testTell
#define malloc testAllocate
#define free testFree
#define fread testRead
#define ferror testReadError
#define fclose testClose
#include "../src/source.c"
#undef fopen
#undef fseek
#undef ftell
#undef malloc
#undef free
#undef fread
#undef ferror
#undef fclose

int main(void) {
  const char* path = "source_failure_test_tmp.cy";
  FILE* file = fopen(path, "wb");
  if (file == NULL) return 1;
  size_t written = fwrite("abc", 1, 3, file);
  int result = fclose(file);
  if (written != 3 || result != 0) { remove(path); return 1; }

  struct {
    enum Failure failure;
    SourceStatus status;
    const char* message;
    int systemError;
  } cases[] = {
    {FAIL_OPEN, SOURCE_IO_ERROR, "无法打开源文件", EDOM},
    {FAIL_SEEK_END, SOURCE_IO_ERROR, "无法定位源文件", EDOM},
    {FAIL_SIZE, SOURCE_IO_ERROR, "无法取得源文件大小", EDOM},
    {FAIL_SEEK_START, SOURCE_IO_ERROR, "无法定位源文件", EDOM},
    {FAIL_ALLOCATE, SOURCE_RESOURCE_ERROR, "内存不足", 0},
    {FAIL_SHORT_READ, SOURCE_IO_ERROR, "未能完整读取源文件", 0},
    {FAIL_READ, SOURCE_IO_ERROR, "未能完整读取源文件", EDOM},
    {FAIL_CLOSE, SOURCE_IO_ERROR, "无法关闭源文件", ERANGE},
  };
  int failures = 0;
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    failure = cases[i].failure;
    closed = allocated = readFailed = 0;
    char sentinel = 0;
    char* buffer = &sentinel;
    size_t length = 123;
    SourceError error = readSource(path, &buffer, &length);
    if (error.status != cases[i].status || error.message == NULL ||
        strcmp(error.message, cases[i].message) != 0 ||
        error.systemError != cases[i].systemError ||
        error.line != 0 || error.column != 0 ||
        buffer != NULL || length != 0 || allocated != 0 ||
        closed != (failure == FAIL_OPEN ? 0 : 1)) {
      fprintf(stderr, "failure case %zu: wrong status, context, or cleanup\n", i);
      failures++;
    }
  }
  if (remove(path) != 0) failures++;
  return failures ? 1 : 0;
}
