module examples.classes;

class Counter {
    i32 value;

    func init(i32 value = 0) -> Counter {
        return Counter { .value = value };
    }

    func read(self) -> i32 {
        return self.value;
    }
}

// 类外方法属于同一模块，与类内方法共同组成封闭的方法集合。
impl Counter.add(self, i32 amount) -> Counter {
    return Counter { .value = self.value + amount };
}

// self 绑定调用者的实例；直接写字段会修改原对象。
impl Counter.increment(self) -> void {
    self.value += 1;
}

class Callback {
    *func(i32) -> i32 run;

    func init(*func(i32) -> i32 run) -> Callback {
        return Callback { .run = run };
    }
}

func twice(i32 value) -> i32 {
    return value * 2;
}

func main() -> void {
    Counter original = Counter.init();
    Counter changed = original.add(4);
    print original.read(); // 0
    print changed.read();  // 4
    original.increment();
    print original.read(); // 1

    *func(*Counter) -> i32 read = &Counter.read;
    print read(&changed); // 4：函数指针调用显式传入接收者地址
    *Counter pointer = &original;
    pointer->increment();
    print pointer->read(); // 2：指针成员方法调用同样修改原实例
    *func(*Counter) -> void increment = &Counter.increment;
    increment(&original);
    print original.read(); // 3：方法指针也修改同一实例
    print Counter.init(5).read(); // 5：临时实例在完整表达式内存活
    Callback callback = Callback.init(&twice);
    print callback.run(3); // 6：函数指针字段调用不注入接收者
    *Callback callback_pointer = &callback;
    print callback_pointer->run(3); // 6：箭头访问函数指针字段同样不注入接收者
}
