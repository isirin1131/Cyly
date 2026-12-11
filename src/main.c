#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#endif

#include "diag/diag.h"
#include "diag/render.h"
#include "scanner.h"
#include "source/load.h"
#include "source/source.h"
#include "tool/debug.h"

// CLI 进程退出码（沿用 sysexits.h 约定，归属命令行驱动层）。
typedef enum : uint8_t {
  EXIT_OK = 0,
  EXIT_USAGE = 64,
  EXIT_SOURCE = 65,
  EXIT_RESOURCE = 70,
  EXIT_IO = 74,
} ExitCode;

static ExitCode exitCodeForSourceStatus(SourceStatus status) {
  switch (status) {
    case SOURCE_OK:        return EXIT_OK;
    case SOURCE_IO_ERROR:  return EXIT_IO;
    case SOURCE_TOO_LARGE:
    case SOURCE_OOM:       return EXIT_RESOURCE;
    case SOURCE_NUL_BYTE:  return EXIT_SOURCE;
  }
  CYLY_ICE("执行到不可达分支");
}

static void reportSourceError(Diag* diag, const char* path, SourceError err) {
  if (err.systemError != 0) {
    diagAtLoc(diag, DIAG_ERROR, path, err.line, err.column, "%s: %s",
              err.message, strerror(err.systemError));
  } else {
    diagAtLoc(diag, DIAG_ERROR, path, err.line, err.column, "%s", err.message);
  }
}

// 目前只是把 token 打印出来，方便调试 scanner。
static void dumpTokens(const SourceMap* sources, FileId fileId, Diag* diag) {
  const SourceFile* file = sourceMapGet(sources, fileId);
  CYLY_ASSERT(file != nullptr);

  size_t lastLine = 0;
  initScanner(file, diag);
  for (;;) {
    Token token = scanToken();
    if (token.type == TOKEN_ERROR) continue;

    SourcePos pos = sourceFilePos(file, token.span.offset);
    CYLY_ASSERT(pos.line != 0);
    if (pos.line != lastLine) {
      printf("%4zu ", pos.line);
      lastLine = pos.line;
    } else {
      printf("   | ");
    }
    printf("%2d '", (int)token.type);
    const char* text = sourceSpanText(sources, token.span);
    if (text != nullptr && token.span.length > 0) {
      fwrite(text, 1, token.span.length, stdout);
    }
    printf("'\n");
    if (token.type == TOKEN_EOF) break;
  }
}

int main(int argc, char* argv[]) {
#ifdef _WIN32
  SetConsoleOutputCP(CP_UTF8); // 否则中文信息在 Windows 控制台中是乱码
#endif

  SourceMap sources = {};
  sourceMapInit(&sources);

  Diag diag = {};
  diagInit(&diag);

  if (argc != 2) {
    diagReport(&diag, DIAG_ERROR, "用法：cyly <path>");
    diagRender(&diag, nullptr, stderr, DIAG_COLOR_AUTO);
    diagFree(&diag);
    sourceMapFree(&sources);
    return EXIT_USAGE;
  }

  FileId fileId = FILE_ID_INVALID;
  SourceError err = {};
  if (!sourceMapLoadFile(&sources, argv[1], &fileId, &err)) {
    reportSourceError(&diag, argv[1], err);
    diagRender(&diag, nullptr, stderr, DIAG_COLOR_AUTO);
    diagFree(&diag);
    sourceMapFree(&sources);
    return exitCodeForSourceStatus(err.status);
  }

  dumpTokens(&sources, fileId, &diag);
  diagRender(&diag, &sources, stderr, DIAG_COLOR_AUTO);

  ExitCode exitCode = diagHasErrors(&diag) ? EXIT_SOURCE : EXIT_OK;
  diagFree(&diag);
  sourceMapFree(&sources);
  return exitCode;
}
