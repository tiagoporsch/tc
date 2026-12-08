// case: values become optionals
// exit: 42
fn may_fail(): ?i64 {
  return 42;
}

fn main(): i64 {
  return may_fail()!;
}

// case: unwrapping null crashes
// exit: 132
fn main(): i64 {
  var a: ?i64 = null;
  return a!;
}

// case: optional variables can be reassigned
// exit: 7
fn main(): i64 {
  var a: ?i64 = null;
  a = 7;
  return a!;
}

// case: optional parameters
// exit: 3
fn unwrap(a: ?u8): u8 {
  return a!;
}

fn main(): i64 {
  return unwrap(3);
}

// case: optional slices
// exit: 5
fn main(): i64 {
  var s: ?[]u8 = "hello";
  return @as(i64, @len(s!));
}

// case: optionals through pointers
// exit: 9
fn main(): i64 {
  var a: ?i64 = null;
  var p: *?i64 = &a;
  p.* = 9;
  return a!;
}

// case: nested optionals
// exit: 4
fn main(): i64 {
  var a: ??i64 = 4;
  return a!!;
}

// case: null is not an integer
// error: variable 'a' is i64, but its initializer is ?void
fn main(): i64 {
  var a: i64 = null;
  return 0;
}

// case: only optionals can be unwrapped
// error: '!' needs an optional, but got i64
fn main(): i64 {
  return 1!;
}

// case: optionals need unwrapping
// error: function 'main' returns i64, but this returns ?i64
fn main(): i64 {
  var a: ?i64 = 1;
  return a;
}

// case: storing an optional keeps the next element
// exit: 5
fn main(): i64 {
  var s: []?u8 = @slice(?u8, @syscall(9, 0, 4096, 3, 34), 2);
  s[1] = 5;
  s[0] = null;
  return @as(i64, s[1]!);
}

// case: optionals in memory keep their sign
// exit: 8
fn main(): i64 {
  var s: []?i8 = @slice(?i8, @syscall(9, 0, 4096, 3, 34), 2);
  s[0] = @as(i8, -4);
  s[1] = @as(i8, 2);
  return @as(i64, s[0]!) / @as(i64, s[1]!) + 10; // -2 + 10, but 126 + 10 if zero extended
}

// case: nested optionals in memory
// exit: 9
fn main(): i64 {
  var s: []??u16 = @slice(??u16, @syscall(9, 0, 4096, 3, 34), 3);
  s[0] = @as(u16, 4);
  s[2] = @as(u16, 5);
  s[1] = null;
  return @as(i64, s[0]!! + s[2]!!);
}
