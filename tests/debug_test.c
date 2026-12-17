#include <string.h>

#include "tool/debug.h"

int main(int argc, char* argv[]) {
  if (argc != 2) return 2;
  if (strcmp(argv[1], "--ice") == 0) {
    CYLY_ICE("坏状态 %s", "boom");
  }
  if (strcmp(argv[1], "--assert") == 0) {
    int value = 0;
    CYLY_ASSERT(value != 0);
    int touched = 0;
    CYLY_ASSERT(++touched == 0);
    return touched == 0 ? 0 : 3;
  }
  return 2;
}
