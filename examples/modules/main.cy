module examples.modules;
import { double_value as twice, triple_value, sample_count } from example_math;

func main() -> void {
    print twice(21); // 42
    print triple_value(7); // 21
    [sample_count]i32 samples = [0; sample_count]; // 导入常量可作数组长度
    print samples.len; // 2
    // helper 与 factor 未导出，不能从当前模块导入。
}
