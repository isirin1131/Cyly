module examples.inherited_union_workarounds;

typedef Page = [4096]u8;

// 方案一：根类只保存页指针或状态字节。
class Root {
    *Page | u8 bits;
}

class Leaf extends Root {
    bits as u8;

    func init() -> Leaf {
        return { bits: 0.to(u8) };
    }
}

func receive(*Root root) -> void {
    if (typeof(root.*.bits) == *Page) {
        *Page page = root.*.bits.as(*Page);
        print page.*[4095];
    } else {
        print root.*.bits.as(u8);
    }
}

func deliver_pointer(*Leaf leaf, *Page page) -> void {
    *Root root = leaf.to(*Root);
    for (u8 status = 7; status <= 8; status = status + 1) {
        root.*.bits = page;
        receive(root);
        leaf.*.bits = status;
        receive(root);
    }
}

// 方案二：页与状态分别作为回调参数，逐次同步交付。
func receive_page(*Page page) -> void {
    print page.*[4095];
}

func receive_status(u8 status) -> void {
    print status;
}

func deliver_separately(
    *Page page,
    *func(*Page) -> void on_page,
    *func(u8) -> void on_status
) -> void {
    for (u8 status = 7; status <= 8; status = status + 1) {
        on_page(page);
        on_status(status);
    }
}

// 方案三：定长状态记录使用专用的零尾缓冲区。
// 此接收函数只读取，不保存指针、不写回缓冲区。
func inspect_record(*Page record) -> void {
    i32 nonzero = 0;
    for (i64 i = 1; i < record.*.len; i = i + 1) {
        if (record.*[i] != 0) nonzero = nonzero + 1;
    }
    print record.*[0];
    print nonzero;
}

func deliver_records(*Page data) -> void {
    Page status_record = [0; 4096];
    for (u8 status = 7; status <= 8; status = status + 1) {
        inspect_record(data);
        status_record[0] = status;
        inspect_record(&status_record);
    }
}

func main() -> void {
    Page page = [165; 4096];
    Leaf leaf = Leaf.init();
    deliver_pointer(&leaf, &page); // 165、7、165、8
    deliver_separately(&page, &receive_page, &receive_status); // 165、7、165、8
    deliver_records(&page); // 165、4095、7、0、165、4095、8、0
    // page 在全部同步交付期间存活，接收端均不保留它的指针。
}
