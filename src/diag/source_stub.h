#ifndef Cyly_diag_source_stub_h
#define Cyly_diag_source_stub_h

#include <stddef.h>
#include <stdint.h>

// 临时源码接口桩：待新的 src/source/ 模块重建后整体替换并删除本文件。
// 仅保留 src/diag/ 编译与单测所需的最小只读数据结构与行查询原语。

typedef uint32_t FileId;
[[maybe_unused]] static constexpr FileId FILE_ID_INVALID = 0;

typedef struct {
  FileId file;
  uint32_t offset;
  uint32_t length;
} Span;

typedef struct {
  size_t line;
  size_t column;
} SourcePos;

typedef struct {
  const char* start;
  size_t length;
} SourceLine;

typedef struct SourceFile {
  FileId id;
  const char* path;
  const char* data;
  uint32_t length;
  uint32_t contentOffset;
  const uint32_t* lineOffsets;
  uint32_t lineCount;
} SourceFile;

typedef struct SourceMap {
  const SourceFile* files;
  uint32_t count;
} SourceMap;

[[maybe_unused]] static inline const SourceFile* sourceMapGet(
    const SourceMap* map, FileId id) {
  if (map == nullptr || map->files == nullptr || id == FILE_ID_INVALID ||
      id > map->count) {
    return nullptr;
  }
  return &map->files[id - 1];
}

[[maybe_unused]] static inline SourcePos sourceFilePos(const SourceFile* file,
                                                       uint32_t offset) {
  SourcePos empty = {0, 0};
  if (file == nullptr || file->lineOffsets == nullptr || file->lineCount == 0) {
    return empty;
  }
  if (offset < file->contentOffset) offset = file->contentOffset;
  if (offset > file->length) offset = file->length;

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
  SourcePos pos = {
      (size_t)lo + 1,
      (size_t)(offset - file->lineOffsets[lo]) + 1,
  };
  return pos;
}

[[maybe_unused]] static inline SourceLine sourceFileLine(const SourceFile* file,
                                                         size_t line) {
  SourceLine empty = {nullptr, 0};
  if (file == nullptr || file->data == nullptr || file->lineOffsets == nullptr ||
      line == 0 || line > file->lineCount) {
    return empty;
  }
  uint32_t idx = (uint32_t)(line - 1);
  uint32_t startOff = file->lineOffsets[idx];
  uint32_t endOff = file->length;
  if (idx + 1 < file->lineCount) {
    endOff = file->lineOffsets[idx + 1] - 1;
    if (endOff > startOff && file->data[endOff - 1] == '\r') {
      endOff--;
    }
  }
  SourceLine slice = {
      file->data + startOff,
      (size_t)(endOff - startOff),
  };
  return slice;
}

#endif
