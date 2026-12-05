fn inc(p: *u8) {
  p.* = p.* + 1.as(u8);
}

fn main(): i64 {
  var a: u8 = 200.as(u8);
  var b: u8 = a + 100.as(u8);
  inc(&b);
  var c: u8 = 250.as(u8) / 3.as(u8);
  var d: u8 = -1.as(u8);
  return b.as(i64) + c.as(i64) + (d - 254.as(u8)).as(i64);
}
