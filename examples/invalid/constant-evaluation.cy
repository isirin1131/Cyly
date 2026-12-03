module examples.invalid.constant_evaluation;

i32 current = 2;
i32 copied = current; // 错误 D16：模块初值不能读取变量
const i32 from_variable = current; // 错误 D04、D11
const i32 cycle_a = cycle_b;
const i32 cycle_b = cycle_a; // 错误 D04：常量依赖成环

func main() -> void {
    i32 count = 2;
    [count]i32 values = [0; count]; // 错误 D05、D11：从未修改也不是常量
    const i32 local = count; // 错误 D04、D11：局部常量不能读取变量
}
