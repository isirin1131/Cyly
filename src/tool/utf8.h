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
// bytes 允许为 nullptr（当 len == 0 时）。
[[nodiscard]] size_t utf8BomLength(const char* bytes, size_t len);

// 解码一个 UTF-8 码点；合法时返回消耗的字节数（1~4）并写入 *outCp，
// 遇到空输入、截断、过长编码、代理项或越界码点时返回 0。
[[nodiscard]] size_t utf8Decode(const unsigned char* bytes, size_t len,
                                uint32_t* outCp);

// 判断码点是否属于控制字符（C0: U+0000..U+001F、DEL: U+007F、C1: U+0080..U+009F）。
[[nodiscard]] bool utf8IsControl(uint32_t cp);

// 估算码点的终端显示列宽（0、1 或 2），不依赖 locale，
// 覆盖控制字符、常见组合零宽标记、中日韩宽字符、全角符号与常见 Emoji。
[[nodiscard]] size_t utf8CodepointWidth(uint32_t cp);

#ifdef __cplusplus
}
#endif

#endif
