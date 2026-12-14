#include "diag/render.h"

#include "tool/debug.h"
#include "tool/term.h"
#include "tool/utf8.h"

static constexpr size_t TAB_WIDTH = 4;

static bool resolveColor(FILE* out, DiagColorMode colorMode) {
  switch (colorMode) {
    case DIAG_COLOR_AUTO:
      return termSupportsColor(out);
    case DIAG_COLOR_ALWAYS:
      termPrepareColor(out);
      return true;
    case DIAG_COLOR_NEVER:
      return false;
  }
  CYLY_ICE("执行到不可达分支");
}

static const char* levelName(DiagLevel level) {
  switch (level) {
    case DIAG_ERROR:   return "error";
    case DIAG_WARNING: return "warning";
    case DIAG_NOTE:    return "note";
  }
  CYLY_ICE("执行到不可达分支");
}

static const char* levelColor(DiagLevel level) {
  switch (level) {
    case DIAG_ERROR:   return TERM_RED;
    case DIAG_WARNING: return TERM_YELLOW;
    case DIAG_NOTE:    return TERM_CYAN;
  }
  CYLY_ICE("执行到不可达分支");
}

// 输出加粗位置前缀 "<path>[:line[:column]]:"。
static void printLocationPrefix(FILE* out, bool color, const char* path,
                                size_t line, size_t column) {
  termBeginStyle(out, color, TERM_BOLD);
  fputs(path, out);
  if (line != 0) {
    fprintf(out, ":%zu", line);
    if (column != 0) fprintf(out, ":%zu", column);
  }
  fputc(':', out);
  termEndStyle(out, color);
}

// 输出诊断头行："<位置或 cyly:> <level:> <message>\n"。
static void printHeader(FILE* out, bool color, DiagLevel level,
                        const char* path, size_t line, size_t column,
                        const char* message) {
  if (path != nullptr) {
    printLocationPrefix(out, color, path, line, column);
  } else {
    termPrintStyled(out, color, TERM_BOLD, "cyly:");
  }
  fputc(' ', out);
  termBeginStyle(out, color, levelColor(level));
  fprintf(out, "%s:", levelName(level));
  termEndStyle(out, color);
  fputc(' ', out);
  fputs(message != nullptr ? message : "", out);
  fputc('\n', out);
}

// 将源码行中的一个 UTF-8 字符或非法字节渲染到终端：
//   - 返回它在终端中占用的视觉列宽，用于累加 visCol 对齐下方的 ^~~~；
//   - 通过 *outStep 返回消耗的源码字节数；
//   - 不可见控制符、行中 BOM 与非法字节统一转为可读占位符，避免破坏终端显示。
static size_t printSourceUnit(FILE* out, const char* s, size_t remaining,
                              size_t visCol, size_t* outStep) {
  uint32_t cp = 0;
  size_t step = utf8Decode((const unsigned char*)s, remaining, &cp);
  if (step == 0) {
    // 非法或截断的 UTF-8 字节：逐字节以十六进制显示，方便排查编码损坏。
    fprintf(out, "<0x%02X>", (unsigned char)s[0]);
    *outStep = 1;
    return 6;
  }

  *outStep = step;
  if (cp == '\t') {
    // 按 4 列制表位对齐展开为空格，避免不同终端 tabstop 导致指示器偏移。
    size_t spaces = TAB_WIDTH - (visCol % TAB_WIDTH);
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
  if (utf8IsControl(cp)) {
    // C0 / DEL 控制字节按单字节 <0xXX> 显示，C1 控制码点按 <U+XXXX> 显示。
    if (cp < 0x80u) {
      fprintf(out, "<0x%02X>", (unsigned)cp);
      return 6;
    }
    fprintf(out, "<U+%04X>", (unsigned)cp);
    return 8;
  }

  // 合法可显示字符按原字节输出，列宽由 utf8CodepointWidth 估算。
  fwrite(s, 1, step, out);
  return utf8CodepointWidth(cp);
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

// 渲染 pos 所在单行源码片段，并在终端视觉列上精准对齐 ^ / ~ 指示器。
static void printSnippet(FILE* out, bool color, const char* caretColor,
                         const SourceFile* file, SourcePos pos,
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
  termBeginStyle(out, color, TERM_GUTTER);
  fprintf(out, " %*zu | ", gutterWidth, pos.line);
  termEndStyle(out, color);

  // 一边打印源码行，一边把字节区间 [startOffset, endOffset) 映射为视觉列 [caretStart, caretEnd)。
  // 两者共享同一轮 printSourceUnit，保证 Tab、全角宽字符、零宽组合符与转义占位绝对对齐。
  size_t visCol = 0;
  size_t caretStart = 0;
  size_t caretEnd = 0;
  bool haveStart = false;
  bool haveEnd = false;
  size_t offset = 0;
  while (offset < line.length) {
    // 当字节偏移抵达或跨过高亮终点时，记录终点对应的视觉列。
    if (!haveEnd && offset >= endOffset) {
      caretEnd = visCol;
      haveEnd = true;
    }
    size_t step = 0;
    size_t width = printSourceUnit(out, line.start + offset,
                                   line.length - offset, visCol, &step);
    // 若高亮起点落在当前多字节字符内部（或恰好对齐其首字节），从该字符的左边界开始标起。
    if (!haveStart && offset + step > startOffset) {
      caretStart = visCol;
      haveStart = true;
    }
    visCol += width;
    offset += step;
  }
  // 起点或终点位于行尾（例如 EOF 或高亮延伸至行末）时，落到整行最终视觉列。
  if (!haveStart) caretStart = visCol;
  if (!haveEnd) caretEnd = visCol;
  fputc('\n', out);

  // 输出指示器行：左边栏留空对齐行号，随后缩进 caretStart 个空格并绘制 ^~~~。
  termBeginStyle(out, color, TERM_GUTTER);
  fprintf(out, " %*s | ", gutterWidth, "");
  termEndStyle(out, color);
  for (size_t i = 0; i < caretStart; i++) fputc(' ', out);

  // 长度大于 0 且占据可见宽度时，用 1 个 '^' 加若干 '~' 覆盖整个范围；
  // 点位置（length == 0）或仅覆盖零宽字符时，至少绘制 1 个 '^'。
  size_t caretWidth = (spanLength > 0 && caretEnd > caretStart)
                          ? caretEnd - caretStart
                          : 1;
  termBeginStyle(out, color, caretColor);
  fputc('^', out);
  for (size_t i = 1; i < caretWidth; i++) fputc('~', out);
  termEndStyle(out, color);
  fputc('\n', out);
}

static void renderOne(const Diagnostic* item, const SourceMap* sources,
                      FILE* out, bool color) {
  switch (item->locKind) {
    case DIAG_LOC_NONE:
      printHeader(out, color, item->level, nullptr, 0, 0, item->message);
      return;
    case DIAG_LOC_PATH:
      printHeader(out, color, item->level, item->path, item->line, item->column,
                  item->message);
      return;
    case DIAG_LOC_SPAN: {
      const SourceFile* file = sourceMapGet(sources, item->span.file);
      if (file == nullptr) {
        printHeader(out, color, item->level, nullptr, 0, 0, item->message);
        return;
      }
      SourcePos pos = sourceFilePos(file, item->span.offset);
      printHeader(out, color, item->level, file->path, pos.line, pos.column,
                  item->message);
      printSnippet(out, color, levelColor(item->level), file, pos,
                   item->span.length);
      return;
    }
  }
  CYLY_ICE("执行到不可达分支");
}

void diagRenderOne(const Diagnostic* item, const SourceMap* sources, FILE* out,
                   DiagColorMode colorMode) {
  if (item == nullptr || out == nullptr) return;
  renderOne(item, sources, out, resolveColor(out, colorMode));
}

void diagRender(const Diag* diag, const SourceMap* sources, FILE* out,
                DiagColorMode colorMode) {
  if (diag == nullptr || out == nullptr) return;
  bool color = resolveColor(out, colorMode);
  for (size_t i = 0; i < diag->count; i++) {
    renderOne(&diag->items[i], sources, out, color);
  }
  if (diag->truncated) {
    printHeader(out, color, DIAG_NOTE, nullptr, 0, 0,
                "内存不足，部分诊断消息未能完整记录");
  }
}
