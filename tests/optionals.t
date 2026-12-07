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
