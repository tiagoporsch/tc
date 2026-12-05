fn main(): i64 {
  var a: i64 = (17 * 2) / 2;
  return add(sub(mul(3, a), 7), 7);
}

fn add(a: i64, b: i64): i64 {
  return a + b;
}

fn sub(a: i64, b: i64): i64 {
  return a - b;
}

fn mul(a: i64, b: i64): i64 {
  return a * b;
}
