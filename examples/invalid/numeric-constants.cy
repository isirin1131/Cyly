module examples.invalid_numeric_constants;

func main() -> void {
    f32 too_large = 3.5e38; // 错误 D11：字面量定型舍入为无穷
    const u8 converted = 256.0.to(u8); // 错误 D11：常量求值遇到越界转换
    const u32 shifted = 1.to(u32) << 32; // 错误 D11：常量求值遇到非法移位
    const i32 minimum = -2147483648;
    const i32 quotient = minimum / -1; // 错误 D11：常量除法溢出
    const i32 remainder = minimum % -1; // 错误 D11：常量求值遇到未定义行为
    const bool zero_divisor = false and (1 / 0 == 0); // 错误 D11：常量零除数独立诊断
}
