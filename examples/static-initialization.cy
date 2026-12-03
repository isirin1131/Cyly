module examples.static_initialization;

typedef Config = { limit: i32, enabled: bool };

// 常量可以引用后面的模块级常量，但依赖不得成环。
const i32 limit = base + 2;
const i32 base = 2;
i32 current = base;
[limit]i32 defaults = [7; limit];
Config settings = { enabled: true, limit: limit };

func main() -> void {
    print limit; // 4
    print defaults.len; // 4
    current = 9;
    print current; // 9：运行期变量独立于具名常量
    print base; // 2
    print limit; // 4
    print settings.limit; // 4

    // 数组长度引用常量；不能改用 current 的初值或当前值。
    [base]i32 local = [0; base];
    print local.len; // 2
    const i64 length = defaults.len; // 合法：长度来自静态数组类型
    print length; // 4
    i32 snapshot = current; // 函数内普通初始化可以读取变量
    print snapshot; // 9

    {
        const i32 base = base + 1; // 初值引用外层常量
        print base; // 3
    }

    const Config preset = { limit: limit, enabled: true };
    const i32 capacity = preset.limit;
    const [capacity]i32 seed = [5; capacity];
    const i32 first = seed[0];
    print first; // 5
    [capacity]i32 copy = seed; // 复制后获得普通可写存储
    *i32 pointer = &copy[0];
    pointer.* = 6;
    print seed[0]; // 5
    print copy[0]; // 6
}
