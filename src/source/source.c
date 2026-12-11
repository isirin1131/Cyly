#include "source/source.h"

#include <stdlib.h>
#include <string.h>

#include "source/internal.h"
#include "tool/debug.h"
#include "tool/utf8.h"

// 扫描缓冲区是否包含 NUL 字节；若存在，计算其 1-based 行号与字节列（跳过开头 BOM）。
static bool findNulLocation(const char* data, size_t len, size_t* outLine,
                            size_t* outColumn) {
  const char* nul = memchr(data, '\0', len);
  if (nul == nullptr) return false;

  size_t line = 1;
  size_t column = 1;
  const char* p = data + utf8BomLength(data, len);
  for (; p < nul; p++) {
    if (*p == '\n') {
      line++;
      column = 1;
    } else {
      column++;
    }
  }
  *outLine = line;
  *outColumn = column;
  return true;
}

// 统一的源码内容校验（长度上限与 NUL 字节禁止），供内存添加与文件加载共用。
static bool validateSourceBytes(const char* data, size_t length,
                                SourceError* outErr) {
  if (length > SOURCE_MAX_BYTES) {
    sourceWriteError(outErr, (SourceError){
                                 .status = SOURCE_TOO_LARGE,
                                 .message = "源文件过大，无法放入源码缓冲区",
                             });
    return false;
  }

  size_t nulLine = 0;
  size_t nulColumn = 0;
  if (length > 0 && findNulLocation(data, length, &nulLine, &nulColumn)) {
    sourceWriteError(outErr, (SourceError){
                                 .status = SOURCE_NUL_BYTE,
                                 .line = nulLine,
                                 .column = nulColumn,
                                 .message = "源文件包含实际 NUL 字节",
                             });
    return false;
  }
  return true;
}

static char* copyString(const char* s) {
  size_t len = strlen(s);
  char* copy = malloc(len + 1);
  if (copy == nullptr) return nullptr;
  memcpy(copy, s, len + 1);
  return copy;
}

// 两遍扫描构建行首偏移表：第 1 遍用 memchr 统计换行数，第 2 遍一次分配填完，零扩容浪费。
static uint32_t* buildLineOffsets(const char* data, uint32_t length,
                                  uint32_t contentOffset,
                                  uint32_t* outLineCount) {
  uint32_t count = 1;
  const char* p = data + contentOffset;
  const char* end = data + length;
  while (p < end) {
    const char* nl = memchr(p, '\n', (size_t)(end - p));
    if (nl == nullptr) break;
    count++;
    p = nl + 1;
  }

  uint32_t* offsets = malloc(sizeof(uint32_t) * count);
  if (offsets == nullptr) return nullptr;

  uint32_t idx = 0;
  offsets[idx++] = contentOffset;
  p = data + contentOffset;
  while (p < end) {
    const char* nl = memchr(p, '\n', (size_t)(end - p));
    if (nl == nullptr) break;
    offsets[idx++] = (uint32_t)((nl - data) + 1);
    p = nl + 1;
  }

  *outLineCount = count;
  return offsets;
}

// 为 SourceMap 预留至少 1 个空槽位（2 倍扩容）。
static bool reserveSlot(SourceMap* map) {
  if (map->count < map->capacity) return true;
  if (map->count == UINT32_MAX) return false;

  uint32_t newCap = map->capacity == 0 ? 4 : map->capacity * 2;
  if (newCap < map->capacity) newCap = UINT32_MAX;
  if ((size_t)newCap > SIZE_MAX / sizeof(SourceFile)) return false;

  SourceFile* next = realloc(map->files, sizeof(SourceFile) * newCap);
  if (next == nullptr) return false;
  map->files = next;
  map->capacity = newCap;
  return true;
}

// 将已通过校验的原文缓冲区建表并登记到 map。
// 成功时 map 接管 data 所有权；失败时不释放 data，由调用方统一清理。
static bool registerBuffer(SourceMap* map, const char* path, char* data,
                           uint32_t length, FileId* outId,
                           SourceError* outErr) {
  uint32_t contentOffset = (uint32_t)utf8BomLength(data, length);
  char* pathCopy = copyString(path != nullptr ? path : "<input>");
  if (pathCopy == nullptr) {
    sourceWriteError(outErr, (SourceError){.status = SOURCE_OOM, .message = "内存不足"});
    return false;
  }

  uint32_t lineCount = 0;
  uint32_t* lineOffsets = buildLineOffsets(data, length, contentOffset, &lineCount);
  if (lineOffsets == nullptr) {
    free(pathCopy);
    sourceWriteError(outErr, (SourceError){.status = SOURCE_OOM, .message = "内存不足"});
    return false;
  }

  if (!reserveSlot(map)) {
    free(lineOffsets);
    free(pathCopy);
    sourceWriteError(outErr, (SourceError){.status = SOURCE_OOM, .message = "内存不足"});
    return false;
  }

  FileId id = map->count + 1;
  map->files[map->count++] = (SourceFile){
      .id = id,
      .path = pathCopy,
      .data = data,
      .length = length,
      .contentOffset = contentOffset,
      .lineOffsets = lineOffsets,
      .lineCount = lineCount,
  };
  *outId = id;
  sourceWriteError(outErr, (SourceError){.status = SOURCE_OK});
  return true;
}

bool sourceMapAdoptBuffer(SourceMap* map, const char* path, char* data,
                          size_t length, FileId* outId, SourceError* outErr) {
  CYLY_ASSERT(map != nullptr && data != nullptr && outId != nullptr);
  *outId = FILE_ID_INVALID;
  if (!validateSourceBytes(data, length, outErr)) return false;
  return registerBuffer(map, path, data, (uint32_t)length, outId, outErr);
}

void sourceMapInit(SourceMap* map) {
  CYLY_ASSERT(map != nullptr);
  *map = (SourceMap){};
}

void sourceMapFree(SourceMap* map) {
  if (map == nullptr) return;
  for (uint32_t i = 0; i < map->count; i++) {
    free(map->files[i].path);
    free(map->files[i].data);
    free(map->files[i].lineOffsets);
  }
  free(map->files);
  *map = (SourceMap){};
}

bool sourceMapAddMemory(SourceMap* map, const char* path, const char* data,
                        size_t length, FileId* outId, SourceError* outErr) {
  CYLY_ASSERT(map != nullptr && outId != nullptr);
  CYLY_ASSERT(length == 0 || data != nullptr);

  *outId = FILE_ID_INVALID;
  if (!validateSourceBytes(data, length, outErr)) return false;

  char* copy = malloc(length + 1);
  if (copy == nullptr) {
    sourceWriteError(outErr, (SourceError){.status = SOURCE_OOM, .message = "内存不足"});
    return false;
  }
  if (length > 0) memcpy(copy, data, length);
  copy[length] = '\0';

  if (!registerBuffer(map, path, copy, (uint32_t)length, outId, outErr)) {
    free(copy);
    return false;
  }
  return true;
}

const SourceFile* sourceMapGet(const SourceMap* map, FileId id) {
  if (map == nullptr || id == FILE_ID_INVALID || id > map->count) {
    return nullptr;
  }
  return &map->files[id - 1];
}

const char* sourceSpanText(const SourceMap* map, Span span) {
  const SourceFile* file = sourceMapGet(map, span.file);
  if (file == nullptr) return nullptr;
  if (span.offset > file->length || span.length > file->length - span.offset) {
    return nullptr;
  }
  return file->data + span.offset;
}

SourcePos sourceFilePos(const SourceFile* file, uint32_t offset) {
  if (file == nullptr || file->lineCount == 0) return (SourcePos){};

  // 将偏移钳制在跳过开头 BOM 后的合法正文区间 [contentOffset, length]。
  if (offset < file->contentOffset) offset = file->contentOffset;
  if (offset > file->length) offset = file->length;

  // 二分查找最后一个满足 lineOffsets[idx] <= offset 的行下标。
  uint32_t lo = 0;
  uint32_t hi = file->lineCount;
  while (lo + 1 < hi) {
    uint32_t mid = lo + (hi - lo) / 2;
    if (file->lineOffsets[mid] <= offset) {
      lo = mid;
    } else {
      hi = mid;
    }
  }

  return (SourcePos){
      .line = (size_t)lo + 1,
      .column = (size_t)(offset - file->lineOffsets[lo]) + 1,
  };
}

SourceLine sourceFileLine(const SourceFile* file, size_t line) {
  if (file == nullptr || line == 0 || line > file->lineCount) {
    return (SourceLine){};
  }

  uint32_t idx = (uint32_t)(line - 1);
  uint32_t startOff = file->lineOffsets[idx];
  uint32_t endOff = file->length;
  if (idx + 1 < file->lineCount) {
    // 非末尾行一定以 '\n' 结尾；仅剥离 CRLF 中的 '\r'，保留行中或行尾的孤立 '\r'。
    endOff = file->lineOffsets[idx + 1] - 1;
    if (endOff > startOff && file->data[endOff - 1] == '\r') {
      endOff--;
    }
  }

  return (SourceLine){
      .start = file->data + startOff,
      .length = (size_t)(endOff - startOff),
  };
}
