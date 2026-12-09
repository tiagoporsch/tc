// case: u8 arithmetic wraps around
// exit: 129
fn increment(p: *u8) {
  p.* = p.* + @as(u8, 1);
}

fn main(): i64 {
  var a: u8 = @as(u8, 200);
  var b: u8 = a + @as(u8, 100); // 300 wraps to 44
  increment(&b);                // 45
  var c: u8 = @as(u8, 250) / @as(u8, 3); // 83
  var d: u8 = -@as(u8, 1);      // 255
  return @as(i64, b) + @as(i64, c) + @as(i64, d - @as(u8, 254)); // 45 + 83 + 1
}

// case: i8 wraps from 127 to -128
// exit: 72
fn widen(x: i8): i64 {
  return @as(i64, x);
}

fn main(): i64 {
  var a: i8 = @as(i8, 127);
  a = a + @as(i8, 1);
  return widen(a) + 200;
}

// case: u16 wraps around
// exit: 2
fn main(): i64 {
  var a: u16 = @as(u16, 65535);
  a = a + @as(u16, 3);
  return @as(i64, a);
}

// case: i32 wraps from its maximum to its minimum
// exit: 72
fn main(): i64 {
  var a: i32 = @as(i32, 2147483647);
  a = a + @as(i32, 1);
  return @as(i64, a) / 16777216 + 200; // -2^31 / 2^24 = -128
}

// case: signed division rounds toward zero
// exit: 7
fn main(): i64 {
  var a: i16 = @as(i16, -7);
  var p: *i16 = &a;
  return @as(i64, p.* / @as(i16, 2)) + 10; // -3 + 10
}

// case: u32 division is unsigned
// exit: 255
fn main(): i64 {
  var a: u32 = @as(u32, 4294967295);
  return @as(i64, a / @as(u32, 16777216));
}

// case: u64 division is unsigned
// exit: 255
fn main(): i64 {
  var a: u64 = @as(u64, -1);
  return @as(i64, a / @as(u64, 72057594037927936)); // (2^64 - 1) / 2^56
}

// case: narrow signed return values are sign extended
// exit: 9
fn minus_one(): i8 {
  return @as(i8, -1);
}

fn main(): i64 {
  return @as(i64, minus_one()) + 10;
}

// case: narrow unsigned return values wrap
// exit: 1
fn max(): u8 {
  return @as(u8, 255);
}

fn main(): i64 {
  return @as(i64, max() + @as(u8, 2));
}

// case: narrow parameters keep their sign
// exit: 72
fn identity(x: i16): i16 {
  return x;
}

fn main(): i64 {
  return @as(i64, identity(@as(i16, -128))) + 200;
}

// case: integer literals take the type they're used as
// exit: 255
fn main(): i64 {
  var x: u8 = 255;
  return x;
}

// case: integer literals must fit their type
// error: variable 'x' is i8, but its initializer is i64
fn main(): i64 {
  var x: i8 = 128;
  return 0;
}

// case: literal operands take the other operand's type
// exit: 4
fn main(): i64 {
  var x: u8 = 250;
  return 10 + x; // u8 arithmetic wraps
}

// case: binary operands widen to the wider type
// exit: 44
fn main(): i64 {
  var x: u8 = 200;
  var y: i16 = 100;
  return x + y - 256;
}

// case: binary operands must have a common type
// error: binary expression needs compatible integer operands, but got i8 and u64
fn main(): i64 {
  return @as(i8, 1) + @as(u64, 1);
}

// case: no implicit conversion between integer types
// error: variable 'b' is i8, but its initializer is u8
fn main(): i64 {
  var a: u8 = @as(u8, 1);
  var b: i8 = a;
  return 0;
}

// case: negative literals
// exit: 0
fn main(): i64 {
  var a: i16 = -1;
  var b: i8 = -128;
  var c: ?i8 = -1;
  return @as(i64, a) + @as(i64, b) + @as(i64, c!) + 130;
}

// case: constant expressions are folded
// exit: 3
fn main(): i64 {
  var x: u8 = 1 + 2;
  return @as(i64, x);
}

// case: folding respects precedence and negation
// exit: 9
fn main(): i64 {
  return -(1 + 2) * 3 + 18;
}

// case: negative constants don't fit unsigned types
// error: variable 'x' is u8, but its initializer is i64
fn main(): i64 {
  var x: u8 = -1;
  return 0;
}

// case: integer literals must fit i64
// error: integer literal is too large
fn main(): i64 {
  return 9223372036854775808;
}

// case: constant expressions must fit i64
// error: constant expression overflows i64
fn main(): i64 {
  return 9223372036854775807 + 1;
}

// case: constant division by zero
// error: division by zero
fn main(): i64 {
  return 1 / 0;
}

// case: widening arithmetic widens its operands
// exit: 100
fn main(): i64 {
  var a: u8 = 100;
  var b: i64 = a + 200; // 300, not 44
  return b / 3;
}

// case: widening a negation widens its operand
// exit: 50
fn main(): i64 {
  var a: u8 = 200;
  var b: i64 = -a; // -200, not 56
  return b / -4;
}

// case: constants that don't fit widen the other operand
// exit: 44
fn main(): i64 {
  var x: u8 = 100;
  return x + 300 - 356; // 400 - 356, in i64
}

// case: arithmetic in a narrow destination still wraps
// exit: 0
fn main(): i64 {
  var x: u8 = 255;
  x = x + 1;
  return @as(i64, x);
}

// case: constants take the type of unsigned operands
// exit: 99
fn main(): i64 {
  var s: []u8 = "abc";
  return @as(i64, s[@len(s) - 1]);
}
