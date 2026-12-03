module examples.singleton_reads;

typedef Foo = { kind: "foo", flag: true };
typedef Bar = { kind: "bar", flag: false };

func source(*i32 calls) -> i32 | null {
    calls.* += 1;
    return 7.to(i32);
}

func fail() -> i32 | null {
    throw 9.to(i32);
}

func main() -> void {
    "foo" | "bar" original = "bar";
    "foo" exact = original.as("foo");
    "foo" | "bar" result = exact;
    print typeof(original) == "bar"; // true：原标签不变
    print typeof(result) == "foo"; // true：结果值为 "foo"

    200 | i32 number = 1.to(i32);
    200 fixed = number.as(200);
    200 | i32 selected = fixed;
    print typeof(selected) == 200; // true
    print number.as(i32); // 1：原载荷不变

    i32 calls = 0;
    null empty = source(&calls).as(null); // 结果为 null，source 仍执行
    i32 | null optional = empty;
    print calls; // 1：操作数只求值一次
    print typeof(optional) == null; // true

    try {
        fail().as(null); // 不能因结果固定而跳过异常
        print 0; // 不执行
    } catch (i32 error) {
        print error; // 9
    }

    Bar bar = { kind: "bar", flag: false };
    Foo | Bar record = bar;
    Foo projected = record.as(Foo);
    "foo" | "bar" kind = projected.kind;
    true | false flag = projected.flag;
    print typeof(kind) == "foo"; // true：嵌套字段遵守单值保证
    print typeof(flag) == true; // true
    print typeof(record) == Bar; // true：读取没有改写原联合
    *"foo" kind_pointer = &projected.kind;
    kind = kind_pointer.*;
    print typeof(kind) == "foo"; // true：经有效指针读取同样适用

    [2]"bar" bars = ["bar"; 2];
    [2]"foo" | [2]"bar" items = bars;
    [2]"foo" foos = items.as([2]"foo");
    kind = foos[1];
    print typeof(kind) == "foo"; // true：数组元素也适用
    print typeof(items) == [2]"bar"; // true
}
