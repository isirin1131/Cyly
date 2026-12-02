module examples.inherited_union_costs;

typedef Page = [4096]u8;

export class Root {
    export Page | u8 bits;
}

export class Leaf extends Root {
    bits as u8;

    func init() -> Leaf {
        return { bits: 0.to(u8) };
    }
}

// 可独立编译的写入口。调用者持有的父类指针可能刚刚写过整页。
export func set_status(*Leaf leaf, u8 status) -> void {
    leaf.*.bits = status;
}

// 进度只在循环结束后发布。两种写法的最终状态相同。
func progress(*Leaf leaf) -> void {
    for (u8 step = 1; step <= 4; step = step + 1) {
        leaf.*.bits = step;
    }
    print leaf.*.bits.as(u8); // 4
}

func batched_progress(*Leaf leaf) -> void {
    u8 final_step = 0;
    for (u8 step = 1; step <= 4; step = step + 1) {
        final_step = step;
    }
    leaf.*.bits = final_step;
    print leaf.*.bits.as(u8); // 4
}

// 传输端按标签接收一页数据或一个状态字节。
func receive_active(*Root root) -> void {
    if (typeof(root.*.bits) == Page) {
        print root.*.bits.as(Page)[4095];
    } else {
        print root.*.bits.as(u8);
    }
}

// 定长记录端按 Page 读取每一条记录，统计首字节及非零尾字节数。
func receive_record(*Root root) -> void {
    Page record = root.*.bits.as(Page);
    i32 nonzero = 0;
    for (i64 i = 1; i < record.len; i = i + 1) {
        if (record[i] != 0) nonzero = nonzero + 1;
    }
    print record[0];
    print nonzero;
}

// 交付页面后立即交付应答码。两个接收端观察同样的写入顺序。
func deliver(*Leaf leaf, *func(*Root) -> void receive) -> void {
    *Root root = leaf.to(*Root);
    Page page = [165; 4096];
    for (u8 status = 7; status <= 8; status = status + 1) {
        root.*.bits = page;
        receive(root);
        set_status(leaf, status);
        receive(root);
    }
}

func main() -> void {
    Leaf leaf = Leaf.init();
    progress(&leaf);
    batched_progress(&leaf);
    deliver(&leaf, &receive_active); // 165、7、165、8
    deliver(&leaf, &receive_record); // 165、4095、7、0、165、4095、8、0
}
