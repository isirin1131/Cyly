#include <stdio.h>
#include <stdlib.h>

#ifdef _WIN32
#include <windows.h>
#endif

#include "diag.h"
#include "scanner.h"
#include "source.h"

// 目前只是把 token 打印出来，方便调试 scanner。
static void dumpTokens(Diag* diag, const char* path, const char* source) {
  size_t line = 0;
  initScanner(source);
  for (;;) {
    Token token = scanToken();
    if (token.type == TOKEN_ERROR) {
      DiagLoc loc = {
          .path = path,
          .source = source,
          .line = token.line,
          .column = token.column,
          .length = token.length,
      };
      diagAt(diag, DIAG_ERROR, loc, "%s", token.error);
      continue;
    }
    if (token.line != line) {
      printf("%4zu ", token.line);
      line = token.line;
    } else {
      printf("   | ");
    }
    printf("%2d '", (int)token.type);
    fwrite(token.start, 1, token.length, stdout);
    printf("'\n");
    if (token.type == TOKEN_EOF) break;
  }
}

int main(int argc, char* argv[]) {
#ifdef _WIN32
  SetConsoleOutputCP(CP_UTF8); // 否则中文信息在 Windows 控制台中是乱码
#endif

  Diag diag;
  diagInit(&diag, stderr);

  if (argc != 2) {
    diagReport(&diag, DIAG_ERROR, "用法：cyly <path>");
    return EXIT_USAGE;
  }

  char* source = NULL;
  size_t length = 0;
  SourceError error = readSource(argv[1], &source, &length);
  switch (error.status) {
    case SOURCE_OK:
      break;
    case SOURCE_HAS_NUL: {
      DiagLoc loc = {.path = argv[1], .line = error.line, .column = error.column};
      diagAt(&diag, DIAG_ERROR, loc, "%s", error.message);
      return EXIT_SOURCE;
    }
    case SOURCE_RESOURCE_ERROR:
      diagFile(&diag, DIAG_ERROR, argv[1], 0, "%s", error.message);
      return EXIT_RESOURCE;
    case SOURCE_IO_ERROR:
      diagFile(&diag, DIAG_ERROR, argv[1], error.systemError, "%s", error.message);
      return EXIT_IO;
  }

  dumpTokens(&diag, argv[1], source);
  free(source);
  return diag.errorCount > 0 ? EXIT_SOURCE : EXIT_OK;
}
