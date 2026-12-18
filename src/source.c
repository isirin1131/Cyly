#include "source.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "tool/debug.h"
#include "tool/utf8.h"

static void* reallocOrDie(void* ptr, size_t size) {
  void* next = realloc(ptr, size);
  if (next == nullptr) CYLY_ICE("内存不足");
  return next;
}

static void indexAndCheck(sourceFile* f, diag* d) {
  // 行表不变量：lineCount >= 1，lineStarts[0] == 0，严格递增，且末项 <= f->len
  // （空文件或末尾字节为 '\n' 时末项等于 f->len，因为新行起点记为 i + 1）。
  uint32_t cap = 32;
  f->lineStarts = reallocOrDie(nullptr, cap * sizeof(uint32_t));
  f->lineStarts[0] = 0;
  f->lineCount = 1;
  uint32_t lastErrLine = 0; // 同一行只报第一处文件级错误

  // 跳过开头合法 BOM（若存在），之后扫描中再遇到 U+FEFF 即判定非法。
  for (uint32_t i = (uint32_t)utf8BomLength(f->bytes, f->len); i < f->len;) {
    uint32_t cp = 0;
    size_t step = utf8Decode(f->bytes + i, f->len - i, &cp);
    const char* err = nullptr;

    if (step == 0) {
      err = "非法的 UTF-8 字节序列";
      step = 1; // 按单字节步进跳过坏字节，配合 lastErrLine 避免同行刷屏
    } else if (cp == '\n') {
      if (f->lineCount == cap) {
        cap *= 2u;
        f->lineStarts =
            reallocOrDie(f->lineStarts, (size_t)cap * sizeof(uint32_t));
      }
      // 记录 '\n' 之后的新行起始偏移；当 '\n' 为末尾字节（i == f->len - 1）时等于 f->len。
      f->lineStarts[f->lineCount++] = i + 1;
    } else if (cp == 0) {
      err = "源码中禁止包含 NUL 字节";
    } else if (cp == UTF8_BOM_CP) {
      err = "仅允许在文件开头出现 UTF-8 BOM";
    } else if (cp == '\r' && (i + 1 == f->len || f->bytes[i + 1] != '\n')) {
      err = "源码中禁止出现孤立的回车符 CR";
    }

    if (err != nullptr && f->lineCount != lastErrLine) {
      lastErrLine = f->lineCount;
      // 文件级错误不附带源码片段，避免将 NUL 或非法 UTF-8 字节直接输出到终端。
      diagReportAt(d, DIAG_ERROR, f->name, f->lineCount, nullptr, 0, "%s", err);
    }
    i += (uint32_t)step;
  }
}

fileId sourceMapAdd(sourceMap* map, diag* d, const char* name,
                    const char* bytes, uint32_t len) {
  if (map->count == map->cap) {
    uint32_t newCap = map->cap ? map->cap * 2u : 8u;
    map->files = reallocOrDie(map->files, (size_t)newCap * sizeof(sourceFile));
    map->cap = newCap;
  }

  fileId id = map->count++;
  map->files[id] = (sourceFile){
      .name = name,
      .bytes = bytes,
      .len = len,
  };
  indexAndCheck(&map->files[id], d);
  return id;
}

const sourceFile* sourceMapGet(const sourceMap* map, fileId file) {
  CYLY_ASSERT(file < map->count);
  return &map->files[file];
}

fileId sourceMapFind(const sourceMap* map, const char* name) {
  for (uint32_t i = 0; i < map->count; i++) {
    if (strcmp(map->files[i].name, name) == 0) return i;
  }
  return FILE_ID_INVALID;
}

uint32_t sourceFileLine(const sourceFile* file, uint32_t offset) {
  CYLY_ASSERT(offset <= file->len);
  // 在左闭右开区间 [lo, hi) 上二分查找满足 lineStarts[lo] <= offset 的最大下标：
  //   - 不变量：lineStarts[lo] <= offset；hi < lineCount 时 lineStarts[hi] > offset，
  //     hi == lineCount 时视作 lineStarts[hi] 为无穷大；
  //   - 退出时：lo + 1 == hi，返回 1 起算行号 lo + 1。
  uint32_t lo = 0, hi = file->lineCount;
  while (lo + 1 < hi) {
    uint32_t mid = lo + (hi - lo) / 2;
    if (file->lineStarts[mid] <= offset) lo = mid;
    else hi = mid;
  }
  return lo + 1;
}

void sourceDiag(const sourceMap* map, diag* d, diagLevel level,
                sourceFileSpan span, const char* fmt, ...) {
  va_list args;
  va_start(args);
  if (span.file == FILE_ID_INVALID) {
    diagReportAtV(d, level, nullptr, 0, nullptr, 0, fmt, args);
  } else {
    const sourceFile* f = sourceMapGet(map, span.file);
    // 半开区间 [beginOffset, endOffset) 允许 endOffset == f->len；
    // 两者相等时（如 EOF 位置）片段长度为 0，diagReportAtV 不会解引用尾后指针。
    CYLY_ASSERT(span.beginOffset <= span.endOffset && span.endOffset <= f->len);
    diagReportAtV(d, level, f->name, sourceFileLine(f, span.beginOffset),
                  f->bytes + span.beginOffset,
                  span.endOffset - span.beginOffset, fmt, args);
  }
  va_end(args);
}
