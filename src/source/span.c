#include "source/span.h"

#include "tool/debug.h"

Span spanMerge(Span a, Span b) {
  if (a.file == FILE_ID_INVALID) return b;
  if (b.file == FILE_ID_INVALID) return a;
  CYLY_ASSERT(a.file == b.file);

  uint32_t start = a.offset < b.offset ? a.offset : b.offset;
  uint64_t endA = (uint64_t)a.offset + a.length;
  uint64_t endB = (uint64_t)b.offset + b.length;
  uint64_t end = endA > endB ? endA : endB;
  CYLY_ASSERT(end - start <= UINT32_MAX);
  return (Span){
      .file = a.file,
      .offset = start,
      .length = (uint32_t)(end - start),
  };
}
