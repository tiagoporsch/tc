fn length(s: []u8): u64 {
  return @len(s);
}

fn main(): i64 {
  var greeting: []u8 = "Hello, World!\n";
  var pointer: *[]u8 = &greeting;
  return @as(i64, length(greeting) + @len(pointer.*));
}
