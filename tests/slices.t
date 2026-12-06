// case: slices returned from functions
// exit: 3
fn letters(): []u8 {
  return "ABC";
}

fn main(): i64 {
  var s: []u8 = letters();
  return @as(i64, @len(s));
}

// case: length of a call result
// exit: 3
fn letters(): []u8 {
  return "ABC";
}

fn main(): i64 {
  return @as(i64, @len(letters()));
}

// case: slices passed through several calls
// exit: 3
fn a(): []u8 {
  return "xyz";
}

fn b(): []u8 {
  return a();
}

fn identity(s: []u8): []u8 {
  return s;
}

fn main(): i64 {
  return @as(i64, @len(identity(b())));
}

// case: assigning a slice
// exit: 4
fn main(): i64 {
  var s: []u8 = "x";
  s = "abcd";
  return @as(i64, @len(s));
}

// case: reading a slice through a pointer
// exit: 3
fn main(): i64 {
  var s: []u8 = "ABC";
  var p: *[]u8 = &s;
  return @as(i64, @len(p.*));
}

// case: assigning a slice through a pointer
// exit: 2
fn main(): i64 {
  var s: []u8 = "ABC";
  var p: *[]u8 = &s;
  p.* = "xy";
  return @as(i64, @len(s));
}

// case: storing a slice through a pointer parameter
// exit: 5
fn set(p: *[]u8, s: []u8) {
  p.* = s;
}

fn main(): i64 {
  var s: []u8 = "a";
  set(&s, "hello");
  return @as(i64, @len(s));
}

// case: slice type names in errors
// error: variable 'x' is []u8, but its initializer is i64
fn main(): i64 {
  var x: []u8 = 1;
  return 0;
}

// case: slices of different element types don't mix
// error: variable 'x' is []i64, but its initializer is []u8
fn main(): i64 {
  var x: []i64 = "a";
  return 0;
}

// case: no arithmetic on slices
// error: binary expression needs integer operands of the same type, but got []u8 and []u8
fn main(): i64 {
  var a: []u8 = "a" + "b";
  return 0;
}

// case: @len needs a slice
// error: '@len' needs a slice, but got i64
fn main(): i64 {
  return @as(i64, @len(1));
}

// case: @len takes one argument
// error: expected )
fn main(): i64 {
  return @as(i64, @len("a", "b"));
}
