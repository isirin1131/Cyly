// 在独立测试中替换系统调用，检查真实文件难以稳定触发的失败和清理路径。
// 生产接口不引入测试用的分配器或 I/O 回调。
#include <errno.h>
#include <stdckdint.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "source/load.h"
#include "source/source.h"
#include "tool/debug.h"
#include "tool/utf8.h"

enum Failure : uint8_t {
  FAIL_OPEN,
  FAIL_SEEK_END,
  FAIL_SIZE,
  FAIL_SEEK_START,
  FAIL_ALLOC_BUFFER,
  FAIL_ALLOC_PATH,
  FAIL_ALLOC_LINES,
  FAIL_ALLOC_SLOTS,
  FAIL_SHORT_READ,
  FAIL_READ,
  FAIL_CLOSE,
};

static enum Failure failure;
static int closed;
static int allocated;
static int allocCalls;
static bool readFailed;

static FILE* testOpen(const char* path, const char* mode) {
  if (failure == FAIL_OPEN) { errno = EDOM; return nullptr; }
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
  allocCalls++;
  if ((failure == FAIL_ALLOC_BUFFER && allocCalls == 1) ||
      (failure == FAIL_ALLOC_PATH && allocCalls == 2) ||
      (failure == FAIL_ALLOC_LINES && allocCalls == 3)) {
    return nullptr;
  }
  void* memory = malloc(size);
  if (memory != nullptr) allocated++;
  return memory;
}

static void* testReallocate(void* ptr, size_t size) {
  if (failure == FAIL_ALLOC_SLOTS) return nullptr;
  void* memory = realloc(ptr, size);
  if (memory != nullptr && ptr == nullptr) allocated++;
  return memory;
}

static void testFree(void* memory) {
  if (memory != nullptr) allocated--;
  free(memory);
}

static size_t testRead(void* buffer, size_t size, size_t count, FILE* file) {
  if (failure == FAIL_READ) {
    errno = EDOM;
    readFailed = true;
    return 0;
  }
  if (failure == FAIL_SHORT_READ) return fread(buffer, size, count - 1, file);
  return fread(buffer, size, count, file);
}

static int testReadError(FILE* file) { return readFailed || ferror(file); }

static int testClose(FILE* file) {
  closed++;
  int result = fclose(file);
  // 测 sourceMapAdoptBuffer 内部分配失败时，文件读完关闭需成功，以便进入建表阶段；
  // 其余场景故意让 fclose 失败并设 ERANGE，验证清理不会覆盖先前错误。
  if (failure == FAIL_ALLOC_PATH || failure == FAIL_ALLOC_LINES ||
      failure == FAIL_ALLOC_SLOTS) {
    return result;
  }
  errno = ERANGE;
  return result == 0 ? EOF : result;
}

#define fopen testOpen
#define fseek testSeek
#define ftell testTell
#define malloc testAllocate
#define realloc testReallocate
#define free testFree
#define fread testRead
#define ferror testReadError
#define fclose testClose
#include "../src/source/source.c"
#include "../src/source/load.c"
#undef fopen
#undef fseek
#undef ftell
#undef malloc
#undef realloc
#undef free
#undef fread
#undef ferror
#undef fclose

int main() {
  const char* path = "source_failure_test_tmp.cy";
  FILE* file = fopen(path, "wb");
  if (file == nullptr) return 1;
  size_t written = fwrite("abc\ndef", 1, 7, file);
  int result = fclose(file);
  if (written != 7 || result != 0) { remove(path); return 1; }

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
    {FAIL_ALLOC_BUFFER, SOURCE_OOM, "内存不足", 0},
    {FAIL_ALLOC_PATH, SOURCE_OOM, "内存不足", 0},
    {FAIL_ALLOC_LINES, SOURCE_OOM, "内存不足", 0},
    {FAIL_ALLOC_SLOTS, SOURCE_OOM, "内存不足", 0},
    {FAIL_SHORT_READ, SOURCE_IO_ERROR, "未能完整读取源文件", 0},
    {FAIL_READ, SOURCE_IO_ERROR, "未能完整读取源文件", EDOM},
    {FAIL_CLOSE, SOURCE_IO_ERROR, "无法关闭源文件", ERANGE},
  };

  int failures = 0;
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    failure = cases[i].failure;
    closed = 0;
    allocated = 0;
    allocCalls = 0;
    readFailed = false;

    SourceMap map = {};
    sourceMapInit(&map);
    FileId id = 99;
    SourceError err = {};
    bool ok = sourceMapLoadFile(&map, path, &id, &err);

    if (ok || id != FILE_ID_INVALID || map.count != 0 ||
        err.status != cases[i].status ||
        err.systemError != cases[i].systemError ||
        err.line != 0 || err.column != 0 ||
        err.message == nullptr || strcmp(err.message, cases[i].message) != 0 ||
        allocated != 0 || closed != (failure == FAIL_OPEN ? 0 : 1)) {
      fprintf(stderr, "failure case %zu: wrong status, error, or cleanup (allocated=%d, closed=%d)\n",
              i, allocated, closed);
      failures++;
    }
    sourceMapFree(&map);
  }

  if (remove(path) != 0) failures++;
  return failures ? 1 : 0;
}
