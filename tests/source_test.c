#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "source/load.h"
#include "source/source.h"

static int failures = 0;

#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
              #cond);                                                  \
      failures++;                                                      \
    }                                                                  \
  } while (0)

static bool writeFile(const char* path, const char* data, size_t len) {
  FILE* file = fopen(path, "wb");
  CHECK(file != nullptr);
  if (file == nullptr) return false;
  size_t written = fwrite(data, 1, len, file);
  int closed = fclose(file);
  CHECK(written == len && closed == 0);
  return written == len && closed == 0;
}

static void testLoadFilesAndNulDetection() {
  const char* path = "source_test_tmp.cy";
  const char* valid[] = {"", "\xEF\xBB\xBFvar a;\r\nprint a;\r\n", "\"a\\0b\""};
  for (size_t i = 0; i < sizeof(valid) / sizeof(valid[0]); i++) {
    if (!writeFile(path, valid[i], strlen(valid[i]))) continue;
    SourceMap map = {};
    sourceMapInit(&map);
    FileId id = FILE_ID_INVALID;
    SourceError err = {.status = SOURCE_IO_ERROR};
    bool ok = sourceMapLoadFile(&map, path, &id, &err);
    CHECK(ok && err.status == SOURCE_OK && id == 1);
    const SourceFile* file = sourceMapGet(&map, id);
    CHECK(file != nullptr);
    if (file != nullptr) {
      CHECK(strcmp(file->path, path) == 0);
      CHECK(file->length == strlen(valid[i]));
      CHECK(memcmp(file->data, valid[i], file->length) == 0);
      CHECK(file->data[file->length] == '\0');
    }
    sourceMapFree(&map);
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
    SourceMap map = {};
    sourceMapInit(&map);
    FileId id = 99;
    SourceError err = {};
    errno = ERANGE; // 旧 errno 不得混入本次错误。
    bool ok = sourceMapLoadFile(&map, path, &id, &err);
    CHECK(!ok && id == FILE_ID_INVALID && map.count == 0);
    CHECK(err.status == SOURCE_NUL_BYTE && err.systemError == 0);
    CHECK(err.line == invalid[i].line && err.column == invalid[i].column);
    CHECK(err.message != nullptr && strcmp(err.message, "源文件包含实际 NUL 字节") == 0);
    sourceMapFree(&map);
  }

  CHECK(remove(path) == 0);

  // 文件不存在：静默传 outErr=nullptr 正常失败；传入 outErr 则保留系统 errno。
  SourceMap map = {};
  sourceMapInit(&map);
  FileId id = 7;
  CHECK(!sourceMapLoadFile(&map, path, &id, nullptr));
  CHECK(id == FILE_ID_INVALID);

  SourceError err = {};
  CHECK(!sourceMapLoadFile(&map, path, &id, &err));
  CHECK(id == FILE_ID_INVALID && err.status == SOURCE_IO_ERROR);
  CHECK(err.systemError != 0 && err.line == 0 && err.column == 0);
  CHECK(err.message != nullptr && strcmp(err.message, "无法打开源文件") == 0);
  sourceMapFree(&map);
}

static void testPosLineSpanAndMultiFile() {
  SourceMap map = {};
  sourceMapInit(&map);

  // 注册 6 个文件，触发 SourceMap 扩容（初始容量 4 -> 8）。
  FileId ids[6] = {};
  const char* contents[6] = {
      "",
      ("\xEF\xBB\xBF" "first\r\nsecond\nthird\r"),
      "\n",
      "a\rb\r\nc",
      "x",
      "y",
  };
  const char* names[6] = {nullptr, "b.cy", "c.cy", "d.cy", "e.cy", "f.cy"};
  for (size_t i = 0; i < 6; i++) {
    SourceError err = {};
    bool ok = sourceMapAddMemory(&map, names[i], contents[i], strlen(contents[i]),
                                 &ids[i], &err);
    CHECK(ok && err.status == SOURCE_OK && ids[i] == (FileId)(i + 1));
  }
  CHECK(map.count == 6 && map.capacity >= 6);

  // 1. 空文件 + nullptr 路径默认 "<input>"
  const SourceFile* f0 = sourceMapGet(&map, ids[0]);
  CHECK(f0 != nullptr && strcmp(f0->path, "<input>") == 0);
  SourcePos pos = sourceFilePos(f0, 0);
  SourceLine line = sourceFileLine(f0, 1);
  CHECK(pos.line == 1 && pos.column == 1);
  CHECK(line.start != nullptr && line.length == 0);
  CHECK(sourceFileLine(f0, 0).start == nullptr);
  CHECK(sourceFileLine(f0, 2).start == nullptr);

  // 2. BOM + CRLF + LF + 行尾孤立 CR
  // "\xEF\xBB\xBFfirst\r\nsecond\nthird\r"
  //  0..2: BOM, 3..7: "first", 8..9: "\r\n", 10..15: "second", 16: '\n', 17..22: "third\r"
  const SourceFile* f1 = sourceMapGet(&map, ids[1]);
  CHECK(f1 != nullptr && f1->lineCount == 3);
  pos = sourceFilePos(f1, 0); // BOM 内部偏移安全钳制到 1:1
  CHECK(pos.line == 1 && pos.column == 1);
  line = sourceFileLine(f1, 1);
  CHECK(line.length == 5 && memcmp(line.start, "first", 5) == 0);

  pos = sourceFilePos(f1, 12); // "cond" in "second"
  CHECK(pos.line == 2 && pos.column == 3);
  line = sourceFileLine(f1, 2);
  CHECK(line.length == 6 && memcmp(line.start, "second", 6) == 0);

  pos = sourceFilePos(f1, 22); // 行尾孤立 '\r' 不被误剥
  CHECK(pos.line == 3 && pos.column == 6);
  line = sourceFileLine(f1, 3);
  CHECK(line.length == 6 && memcmp(line.start, "third\r", 6) == 0);

  // 3. 单换行 "\n" 的第 1 行与第 2 行（EOF）
  const SourceFile* f2 = sourceMapGet(&map, ids[2]);
  pos = sourceFilePos(f2, 0);
  CHECK(pos.line == 1 && pos.column == 1 && sourceFileLine(f2, 1).length == 0);
  pos = sourceFilePos(f2, 1);
  CHECK(pos.line == 2 && pos.column == 1 && sourceFileLine(f2, 2).length == 0);

  // 4. 行中孤立 CR 保留、行尾 CRLF 的 CR 剥离
  const SourceFile* f3 = sourceMapGet(&map, ids[3]);
  pos = sourceFilePos(f3, 1);
  line = sourceFileLine(f3, 1);
  CHECK(pos.line == 1 && pos.column == 2);
  CHECK(line.length == 3 && memcmp(line.start, "a\rb", 3) == 0);

  // 5. Span 合并、原文切片与无效入参防护
  Span s1 = {ids[1], 3, 5};  // "first"
  Span s2 = {ids[1], 10, 6}; // "second"
  Span merged = spanMerge(s1, s2);
  CHECK(merged.file == ids[1] && merged.offset == 3 && merged.length == 13);
  Span mergedRev = spanMerge(s2, s1);
  CHECK(mergedRev.file == merged.file && mergedRev.offset == merged.offset &&
        mergedRev.length == merged.length);
  Span invalidSpan = {};
  CHECK(spanMerge(invalidSpan, s1).offset == s1.offset);
  CHECK(spanMerge(s1, invalidSpan).offset == s1.offset);

  const char* text = sourceSpanText(&map, s2);
  CHECK(text != nullptr && memcmp(text, "second", 6) == 0);
  CHECK(sourceSpanText(&map, (Span){ids[1], 100, 1}) == nullptr);
  CHECK(sourceSpanText(&map, (Span){FILE_ID_INVALID, 0, 0}) == nullptr);
  CHECK(sourceMapGet(&map, FILE_ID_INVALID) == nullptr);
  CHECK(sourceMapGet(&map, 99) == nullptr);
  CHECK(sourceMapGet(nullptr, ids[0]) == nullptr);
  CHECK(sourceFilePos(nullptr, 0).line == 0);
  CHECK(sourceFileLine(nullptr, 1).start == nullptr);

  sourceMapFree(&map);
}

int main() {
  testLoadFilesAndNulDetection();
  testPosLineSpanAndMultiFile();
  return failures ? 1 : 0;
}
