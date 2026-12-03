module examples.invalid.constant_storage;

typedef Config = { size: i32 };
const i32 limit = 2;
const Config config = { size: limit };
const [limit]i32 values = [0; limit];

func main() -> void {
    limit = 3; // 错误 D11：常量是右值
    config.size = 3; // 错误 D11：常量字段也是右值
    values[0] = 1; // 错误 D11：常量元素也是右值
    *i32 p = &limit; // 错误 D11：常量不可取地址
    *i32 field = &config.size; // 错误 D11
    *i32 element = &values[0]; // 错误 D11
}
