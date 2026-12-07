#ifndef Cyly_diag_utf8_h
#define Cyly_diag_utf8_h

// diag 模块内部头文件；外部请统一包含 "diag/diag.h"。

#include <stddef.h>
#include <stdint.h>

// 解码一个 UTF-8 码点；合法时返回消耗的字节数（1~4）并写入 *outCp，
// 遇到空输入、截断、过长编码、代理项或越界码点时返回 0。
size_t utf8Decode(const unsigned char* bytes, size_t len, uint32_t* outCp);

// 估算码点的终端显示列宽（0、1 或 2），覆盖常见中日韩、全角符号、emoji 与零宽字符。
size_t utf8CodepointWidth(uint32_t cp);

#endif
