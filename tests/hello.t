// case: printing hello world
// output: Hello, World!\n
fn print(s: []u8): i64 {
  return @syscall(1, 1, &s[0], @len(s));
}

fn main(): i64 {
  var written: i64 = print("Hello, World!\n");
  return written - 14;
}
