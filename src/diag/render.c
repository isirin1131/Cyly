#include "diag/render.h"

#include "tool/debug.h"
#include "tool/utf8.h"

static constexpr size_t TAB_WIDTH = 4;

static const char* levelName(DiagLevel level) {
  switch (level) {
    case DIAG_ERROR:   return "error";
    case DIAG_WARNING: return "warning";
    case DIAG_NOTE:    return "note";
  }
  CYLY_ICE("执行到不可达分支");
}

// 输出位置前缀 "<path>[:line[:column]]:"。
static void printLocationPrefix(FILE* out, const char* path, size_t line,
                                size_t column) {
  fputs(path, out);
  if (line != 0) {
    fprintf(out, ":%zu", line);
    if (column != 0) fprintf(out, ":%zu", column);
  }
  fputc(':', out);
}

// 输出诊断头行："<位置或 cyly:> <level:> <message>\n"。
static void printHeader(FILE* out, DiagLevel level, const char* path,
                        size_t line, size_t column, const char* message) {
  if (path != nullptr) {
    printLocationPrefix(out, path, line, column);
  } else {
    fputs("cyly:", out);
  }
  fprintf(out, " %s: %s\n", levelName(level),
          message != nullptr ? message : "");
}

// 将源码行中的一个 UTF-8 字符或非法字节输出到 out：
//   - 返回本次输出计入的字符列数（普通合法码点统一按 1 列计，不做 Unicode 宽窄表估算）；
//   - 通过 *outStep 返回消耗的源码字节数；
//   - 不可见控制符、BiDi 控制符、行中 BOM 与非法字节统一转为可读占位符。
static size_t printSourceUnit(FILE* out, const char* s, size_t remaining,
                              size_t col, size_t* outStep) {
  uint32_t cp = 0;
  size_t step = utf8Decode(s, remaining, &cp);
  if (step == 0) {
    // 非法或截断的 UTF-8 字节：逐字节以十六进制显示，方便排查编码损坏。
    fprintf(out, "<0x%02X>", (unsigned char)s[0]);
    *outStep = 1;
    return 6;
  }

  *outStep = step;
  if (cp == '\t') {
    // 按 4 列制表位对齐展开为空格，避免不同终端 tabstop 导致指示器偏移。
    size_t spaces = TAB_WIDTH - (col % TAB_WIDTH);
    for (size_t i = 0; i < spaces; i++) fputc(' ', out);
    return spaces;
  }
  if (cp == '\r') {
    // CRLF 中的 '\r' 已在行切片阶段剥离，此处出现的必然是孤立 CR。
    fputs("<CR>", out);
    return 4;
  }
  if (cp == UTF8_BOM_CP) {
    // 文件开头的 BOM 已被跳过，出现在正文中间的 U+FEFF 显式标出。
    fputs("<BOM>", out);
    return 5;
  }
  if (utf8IsBidiControl(cp)) {
    // 显式双向控制符转义为 <U+XXXX>，避免双向终端反转视觉顺序。
    fprintf(out, "<U+%04X>", (unsigned)cp);
    return 8;
  }
  if (utf8IsControl(cp)) {
    // C0 / DEL 控制字节按单字节 <0xXX> 显示，C1 控制码点按 <U+XXXX> 显示。
    if (cp < 0x80u) {
      fprintf(out, "<0x%02X>", (unsigned)cp);
      return 6;
    }
    fprintf(out, "<U+%04X>", (unsigned)cp);
    return 8;
  }

  fwrite(s, 1, step, out);
  return 1;
}

// 计算十进制行号的字符宽度，用于对齐源码行与指示器行的左边栏。
static int lineNumberWidth(size_t line) {
  int width = 1;
  while (line >= 10) {
    line /= 10;
    width++;
  }
  return width;
}

// 渲染 pos 所在单行源码片段，并在下方绘制 ^ / ~ 指示器。
static void printSnippet(FILE* out, const SourceFile* file, SourcePos pos,
                         size_t spanLength) {
  SourceLine line = sourceFileLine(file, pos.line);
  if (line.start == nullptr || pos.line == 0 || pos.column == 0) return;

  // 将 1-based 字节列与高亮长度夹紧到当前行 [0, line.length] 范围内；
  // 跨行 Span 在此处自然截断到首行末尾，且无符号减法不会下溢。
  size_t startOffset = pos.column - 1;
  if (startOffset > line.length) startOffset = line.length;
  size_t endOffset = spanLength > line.length - startOffset
                         ? line.length
                         : startOffset + spanLength;

  int gutterWidth = lineNumberWidth(pos.line);
  fprintf(out, " %*zu | ", gutterWidth, pos.line);

  // 一边打印源码行，一边把字节区间 [startOffset, endOffset) 映射为列区间 [caretStart, caretEnd)。
  size_t col = 0;
  size_t caretStart = 0;
  size_t caretEnd = 0;
  bool haveStart = false;
  bool haveEnd = false;
  size_t offset = 0;
  while (offset < line.length) {
    if (!haveEnd && offset >= endOffset) {
      caretEnd = col;
      haveEnd = true;
    }
    size_t step = 0;
    size_t width =
        printSourceUnit(out, line.start + offset, line.length - offset, col, &step);
    if (!haveStart && offset + step > startOffset) {
      caretStart = col;
      haveStart = true;
    }
    col += width;
    offset += step;
  }
  if (!haveStart) caretStart = col;
  if (!haveEnd) caretEnd = col;
  fputc('\n', out);

  // 输出指示器行：左边栏留空对齐行号，随后缩进 caretStart 个空格并绘制 ^~~~。
  fprintf(out, " %*s | ", gutterWidth, "");
  for (size_t i = 0; i < caretStart; i++) fputc(' ', out);

  size_t caretWidth = (spanLength > 0 && caretEnd > caretStart)
                          ? caretEnd - caretStart
                          : 1;
  fputc('^', out);
  for (size_t i = 1; i < caretWidth; i++) fputc('~', out);
  fputc('\n', out);
}

static void renderOne(const Diagnostic* item, const SourceMap* sources,
                      FILE* out) {
  switch (item->locKind) {
    case DIAG_LOC_NONE:
      printHeader(out, item->level, nullptr, 0, 0, item->message);
      return;
    case DIAG_LOC_PATH:
      printHeader(out, item->level, item->path, item->line, item->column,
                  item->message);
      return;
    case DIAG_LOC_SPAN: {
      const SourceFile* file = sourceMapGet(sources, item->span.file);
      if (file == nullptr) {
        printHeader(out, item->level, nullptr, 0, 0, item->message);
        return;
      }
      SourcePos pos = sourceFilePos(file, item->span.offset);
      printHeader(out, item->level, file->path, pos.line, pos.column,
                  item->message);
      printSnippet(out, file, pos, item->span.length);
      return;
    }
  }
  CYLY_ICE("执行到不可达分支");
}

void diagRenderOne(const Diagnostic* item, const SourceMap* sources, FILE* out) {
  if (item == nullptr || out == nullptr) return;
  renderOne(item, sources, out);
}

void diagRender(const Diag* diag, const SourceMap* sources, FILE* out) {
  if (diag == nullptr || out == nullptr) return;
  for (size_t i = 0; i < diag->count; i++) {
    renderOne(&diag->items[i], sources, out);
  }
  if (diag->truncated) {
    printHeader(out, DIAG_NOTE, nullptr, 0, 0,
                "内存不足，部分诊断消息未能完整记录");
  }
}
