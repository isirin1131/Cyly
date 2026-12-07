#include <stdio.h>
#include <stdlib.h>

#ifdef _WIN32
#include <windows.h>
#endif

#include "diag/diag.h"
#include "scanner.h"
#include "source.h"

// 目前只是把 token 打印出来，方便调试 scanner。
static void dumpTokens(Diag* diag, const char* path, const char* source) {
  size_t line = 0;
  initScanner(path, source, diag);
  for (;;) {
    Token token = scanToken();
    if (token.type == TOKEN_ERROR) continue;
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
  ExitCode status = readSource(argv[1], &source, &length, &diag);
  if (status != EXIT_OK) return status;

  dumpTokens(&diag, argv[1], source);
  free(source);
  return diagHasErrors(&diag) ? EXIT_SOURCE : EXIT_OK;
}
