module example_shapes;

export impl Rect.perimeter(self) -> i32 {
    return 2 * (self.width + self.height);
}

export impl Square.perimeter(self) -> i32 {
    return 4 * self.side;
}
