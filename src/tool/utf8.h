#ifndef Cyly_tool_utf8_h
#define Cyly_tool_utf8_h

#include <stddef.h>
#include <stdint.h>

// UTF-8 BOM（U+FEFF，字节序列 EF BB BF）常量。
[[maybe_unused]] static constexpr uint32_t UTF8_BOM_CP = 0xFEFFu;
[[maybe_unused]] static constexpr size_t UTF8_BOM_LEN = 3;

#ifdef __cplusplus
extern "C" {
#endif

// 若 bytes[0..len) 以 UTF-8 BOM（EF BB BF）开头，返回 UTF8_BOM_LEN（3），否则返回 0。
// bytes 为 nullptr 或 len < UTF8_BOM_LEN 时返回 0。
[[nodiscard]] size_t utf8BomLength(const char* bytes, size_t len);

// 解码一个 UTF-8 码点；合法时返回消耗的字节数（1~4），若 outCp 非空则写入 *outCp。
// 遇到空指针、空输入、截断、过长编码、代理项或越界码点时返回 0（且不修改 *outCp）。
[[nodiscard]] size_t utf8Decode(const char* bytes, size_t len, uint32_t* outCp);

#ifdef __cplusplus
}
#endif

#endif
