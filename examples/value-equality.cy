module examples.value_equality;

typedef Point = { x: i32, y: i32 };
typedef SamePoint = { y: i32, x: i32 };
typedef Record = {
    point: Point,
    samples: [2]i32,
    name: string,
    link: *i32 | null,
    state: "ready" | string
};

func left_value(*i32 calls) -> "foo" | string {
    calls.* += 1;
    return "foo";
}

func right_value(*i32 calls) -> string {
    print calls.*; // 1：左操作数先求值，且只执行一次
    calls.* += 1;
    return "foo";
}

func main() -> void {
    "foo" | "bar" | string a = "foo";
    string text = "foo";
    print a == "foo";           // true：字面量值比较
    a = text;
    print typeof(a) == "foo";   // false：当前成员为 string
    print a == "foo";           // true：内容仍为 "foo"
    a = "bar";
    print a == "foo";           // false
    print a.as("foo") == "foo"; // true：单值读取不代表原值相等

    string | null optional = null;
    print optional == null; // true
    optional = text;
    print optional != null; // true
    print optional == text; // true

    true | bool flag = true;
    bool enabled = true;
    flag = enabled;
    print flag == true;         // true：布尔值相等
    print typeof(flag) == true; // false：当前成员为 bool

    Point p = { x: 1, y: 2 };
    SamePoint q = { y: 2, x: 1 };
    print p == q; // true：字段声明顺序不改变结构身份
    q.y = 3;
    print p != q; // true

    i32 first = 7;
    i32 second = 7;
    Record left = {
        point: p,
        samples: [10, 20],
        name: "A\0B",
        link: &first,
        state: "ready"
    };
    Record right = left;
    string ready = "ready";
    right.state = ready;
    print typeof(left.state) == typeof(right.state); // false
    print left == right; // true：联合字段按当前值比较

    right.samples[1] = 21;
    print left != right; // true：数组字段逐元素比较
    right.samples[1] = 20;
    right.link = &second;
    print left == right; // false：所指整数虽相等，指针地址不同
    right.link = &first;
    right.name = "A\0C";
    print left == right; // false：字符串比较 NUL 后的内容

    Point | null maybe_point = p;
    print maybe_point == p; // true：联合中当前结构成员按字段比较
    maybe_point = null;
    print maybe_point == p; // false：空值不同于结构值

    i32 calls = 0;
    print left_value(&calls) == right_value(&calls); // true
    print calls; // 2：两个操作数均只执行一次
}
