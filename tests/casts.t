// case: widening keeps the value
// exit: 200
fn main(): i64 {
  // The cast happens before the negation and the division.
  return -@as(i64, @as(u8, 200)) / 2 + 300; // -200 / 2 + 300
}

// case: casting a dereferenced value
// exit: 21
fn main(): i64 {
  var a: u8 = @as(u8, 7);
  var p: *u8 = &a;
  return @as(i64, p.*) * 3;
}

// case: signed to wider unsigned sign extends first
// exit: 255
fn main(): i64 {
  var a: i8 = @as(i8, -1);
  return @as(i64, @as(u16, a)) / 256; // 0xFFFF / 256
}

// case: pointers can't be cast
// error: can't cast *i64 to i64
fn main(): i64 {
  var a: i64 = 1;
  return @as(i64, &a);
}

// case: can't cast to a slice
// error: can't cast i64 to []u8
fn main(): i64 {
  var s: []u8 = @as([]u8, 1);
  return 0;
}

// case: void can't be cast
// error: can't cast void to i64
fn nothing() {}

fn main(): i64 {
  @as(i64, nothing());
  return 0;
}

// case: missing operand
// error: expected ,
fn main(): i64 {
  return @as(i64);
}

// case: the type comes first
// error: expected a type
fn main(): i64 {
  return @as(1, i64);
}
