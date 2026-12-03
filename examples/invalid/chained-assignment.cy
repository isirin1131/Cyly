module examples.invalid_chained_assignment;

func main() -> void {
    i32 a = 0;
    i32 b = 0;
    a = b = 1; // 错误：连续赋值
    a = (b = 1); // 错误：括号不豁免嵌套赋值限制
    a += (b = 1); // 错误：复合赋值同样受限
    print a = 4; // 错误：赋值不能作打印操作数
    bool flag = false;
    if (flag = true) print a; // 错误：即使写入 bool，赋值也不是条件表达式
}
