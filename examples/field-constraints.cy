module examples.field_constraints;

// 父类只保存共同数据，子类新增自己的专用字段。
class Entity {
    i64 id;

    func init(i64 id) -> Entity {
        return Entity { .id = id };
    }
}

class User extends Entity {
    i32 value;

    func init(i64 id, i32 value) -> User {
        return super.init(id) { .value = value };
    }
}

func main() -> void {
    User user = User.init(1, 7);
    user.value += 1;
    *Entity parent = (&user).to(*Entity);
    parent.*.id = 2;
    print user.id; // 2：父类视图访问同一前缀
    print user.value; // 8：专用字段直接具有 i32 类型
    *i32 slot = &user.value;
    slot.* += 1;
    print user.value; // 9
}
