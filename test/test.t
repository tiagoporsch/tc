fn mul17(a: *i64) {
  a.* = a.* * 17;
}

fn main(): i64 {
  var a: i64 = 3;
  mul17(&a);
  return a;
}
