// case: true
// exit: 1
fn main(): bool {
  return true;
}

// case: false
// exit: 0
fn main(): bool {
  return false;
}

// case: bool variables, parameters and returns
// exit: 1
fn identity(b: bool): bool {
  return b;
}

fn main(): bool {
  var b: bool = false;
  b = true;
  return identity(b);
}

// case: optional bools
// exit: 1
fn main(): bool {
  var b: ?bool = null;
  b = true;
  return b!;
}

// case: equal
// exit: 1
fn main(): bool {
  return 3 == 3;
}

// case: not equal
// exit: 0
fn main(): bool {
  return 3 != 3;
}

// case: less
// exit: 1
fn main(): bool {
  return 2 < 3;
}

// case: less or equal
// exit: 0
fn main(): bool {
  return 4 <= 3;
}

// case: greater
// exit: 0
fn main(): bool {
  return 3 > 3;
}

// case: greater or equal
// exit: 1
fn main(): bool {
  return 3 >= 3;
}

// case: signed comparison
// exit: 1
fn main(): bool {
  return @as(i8, -1) < 0;
}

// case: unsigned comparison
// exit: 1
fn main(): bool {
  return @as(u8, 255) > 0;
}

// case: comparison operands widen to the wider type
// exit: 1
fn main(): bool {
  var x: u8 = 200;
  var y: i16 = -1;
  return y < x;
}

// case: comparisons widen arithmetic operands
// exit: 1
fn main(): bool {
  var a: u8 = 100;
  var y: i16 = 299;
  return a + 200 > y; // 300 in i16, not 44
}

// case: comparison operands must have a common type
// error: comparison needs compatible integer operands, but got i8 and u8
fn main(): bool {
  var x: i8 = -1;
  var y: u8 = 255;
  return x < y;
}

// case: compared constants must fit the other operand's type
// error: comparison needs compatible integer operands, but got u8 and i64
fn main(): bool {
  var x: u8 = 0;
  return x == 256;
}

// case: compared constants take the other operand's type
// exit: 1
fn main(): bool {
  return @len("abc") == 3;
}

// case: comparisons bind looser than arithmetic
// exit: 1
fn main(): bool {
  return 1 + 2 * 3 == 7;
}

// case: unwrap then compare
// exit: 1
fn main(): bool {
  var x: ?i64 = 3;
  return x! == 3;
}

// case: bools are not integers
// error: variable 'x' is i64, but its initializer is bool
fn main(): i64 {
  var x: i64 = true;
  return 0;
}

// case: no arithmetic on bools
// error: binary expression needs integer operands, but got bool and i64
fn main(): i64 {
  return true + 1;
}

// case: comparisons don't chain
// error: binary expression needs integer operands, but got bool and i64
fn main(): bool {
  return 1 < 2 < 3;
}

// case: bools can't be compared
// error: binary expression needs integer operands, but got bool and bool
fn main(): bool {
  return true == true;
}

// case: bools can't be negated
// error: '-' needs an integer operand, but got bool
fn main(): bool {
  return -true;
}
