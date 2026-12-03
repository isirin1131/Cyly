module invalid.value_equality;

typedef Point = { x: i32, y: i32 };
typedef ExtraPoint = { x: i32, y: i32, z: i32 };
typedef Mixed = { value: i32 | string };

class Marker {
    func init() -> Marker {
        return Marker {};
    }
}

func main() -> void {
    i32 number = 1;
    print number == i32; // 错误：类型名不是值
    print i32 == u8;     // 错误：不能以普通 == 比较类型名

    Point point = { x: 1, y: 2 };
    ExtraPoint extra = { x: 1, y: 2, z: 3 };
    print point == extra; // 错误：不作字段子集匹配

    [2]i32 pair = [1, 2];
    [3]i32 triple = [1, 2, 3];
    print pair == triple; // 错误：数组长度不同
    [2]i64 wide = [1, 2];
    print pair == wide;   // 错误：数组元素静态类型不同

    Mixed first = { value: 1.to(i32) };
    Mixed second = first;
    print first == second; // 错误：联合字段中 i32 与 string 无比较规则
    [2]Mixed records = [first, second];
    print records == records; // 错误：不可比较性递归到数组

    i32 | string value = 1.to(i32);
    if (typeof(value) == i32) {
        print value == number; // 错误：类型测试不消去 string 成员组合
    }

    Marker marker = Marker.init();
    print marker == marker; // 错误：同类空实例也不自动获得相等运算
}
