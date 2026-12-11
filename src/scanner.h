#ifndef Cyly_scanner_h
#define Cyly_scanner_h

#include <stddef.h>
#include <stdint.h>

#include "diag/diag.h"
#include "source/source.h"

typedef enum : uint8_t {
  // Single-character tokens.
  TOKEN_LEFT_PAREN,  // (
  TOKEN_RIGHT_PAREN, // )
  TOKEN_LEFT_BRACE,  // {
  TOKEN_RIGHT_BRACE, // }
  TOKEN_COMMA,       // ,
  TOKEN_DOT,         // .
  TOKEN_MINUS,       // -
  TOKEN_PLUS,        // +
  TOKEN_SLASH,       // /
  TOKEN_STAR,        // *
  TOKEN_SEMICOLON,   // ;
  // One or two character tokens.
  TOKEN_BANG,          // !
  TOKEN_BANG_EQUAL,    // !=
  TOKEN_EQUAL,         // =
  TOKEN_EQUAL_EQUAL,   // ==
  TOKEN_GREATER,       // >
  TOKEN_GREATER_EQUAL, // >=
  TOKEN_LESS,          // <
  TOKEN_LESS_EQUAL,    // <=
  // Literals.
  TOKEN_IDENTIFIER, // 标识符: [a-zA-Z_][a-zA-Z_0-9]*
  TOKEN_STRING,     // 字符串字面量: "this is a string.\n"
  TOKEN_NUMBER,     // 数字字面量: 123 / 123.45
  // Keywords.
  TOKEN_AND,    // and
  TOKEN_OR,     // or
  TOKEN_FALSE,  // false
  TOKEN_TRUE,   // true
  TOKEN_ELSE,   // else
  TOKEN_FOR,    // for
  TOKEN_WHILE,  // while
  TOKEN_FUNC,   // func
  TOKEN_IF,     // if
  TOKEN_NULL,   // null
  TOKEN_PRINT,  // print
  TOKEN_RETURN, // return
  TOKEN_VAR,    // var

  TOKEN_ERROR, // 词法错误，span 保留发生错误的原文区间
  TOKEN_EOF    // 文件结束，span 为指向结尾的零长度区间
} TokenType;

typedef struct {
  TokenType type;
  Span span; // 指向 SourceFile 原文的连续字节区间（未经任何改写）。
} Token;

#ifdef __cplusplus
extern "C" {
#endif

// 初始化词法扫描器；file 与 file->data 须非 nullptr，且在扫描期间保持有效。
// 起始位置自动使用 file->contentOffset（已跳过开头 UTF-8 BOM）；
// diag 为 nullptr 时静默扫描（仍返回 TOKEN_ERROR）。
void initScanner(const SourceFile* file, Diag* diag);
[[nodiscard]] Token scanToken();

// 把字符串字面量原文（含两侧引号）的转义序列解码为字符串字节值。
// raw 须非 nullptr 且 rawLen >= 2；out 至少需要 rawLen 字节。
// 成功返回 true 并写入 *outLength；遇到未知转义返回 false 且 *outLength 归零。
// 支持：\n \r \t \0 \\ \"
[[nodiscard]] bool decodeStringLiteral(const char* raw, size_t rawLen,
                                       char* out, size_t* outLength);

#ifdef __cplusplus
}
#endif

#endif
