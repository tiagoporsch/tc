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

// case: null equals null
// exit: 1
fn main(): bool {
  var a: ?i64 = null;
  return a == null;
}

// case: a value doesn't equal null
// exit: 1
fn main(): bool {
  var a: ?i64 = 0;
  return a != null;
}

// case: null can be on either side
// exit: 1
fn main(): bool {
  var a: ?u8 = 3;
  return null != a;
}

// case: checking for null before unwrapping
// exit: 5
fn get(a: ?i64): i64 {
  if (a == null) {
    return 0;
  }
  return a!;
}

fn main(): i64 {
  return get(null) + get(5);
}

// case: comparing optional slices with null
// exit: 1
fn main(): bool {
  var s: ?[]u8 = "hello";
  return s != null;
}

// case: comparing nested optionals with null
// exit: 1
fn main(): bool {
  var a: ?i64 = null;
  var b: ??i64 = a;
  if (b != null) {
    return b! == null;
  }
  return false;
}

// case: comparing optionals in memory with null
// exit: 1
fn main(): bool {
  var s: []?u8 = @slice(?u8, @syscall(9, 0, 4096, 3, 34), 2);
  s[0] = null;
  s[1] = 0;
  if (s[0] == null) {
    return s[1] != null;
  }
  return false;
}

// case: only optionals can be compared with null
// error: only optionals can be compared with null, but got i64
fn main(): bool {
  return 1 == null;
}

// case: null can't be ordered
// error: binary expression needs integer operands, but got ?i64 and ?void
fn main(): bool {
  var a: ?i64 = 1;
  return a < null;
}

// case: '?' unwraps a value
// exit: 6
fn double(a: ?i64): ?i64 {
  return a? * 2;
}

fn main(): i64 {
  return double(3)!;
}

// case: '?' returns null
// exit: 1
fn double(a: ?i64): ?i64 {
  return a? * 2;
}

fn main(): bool {
  return double(null) == null;
}

// case: '?' in the middle of an expression drops what was pushed
// exit: 7
fn add(a: i64, b: i64): i64 {
  return a + b;
}

fn sum(a: ?i64, b: ?i64): ?i64 {
  return add(1, a? + add(2, b?));
}

fn main(): i64 {
  if (sum(null, 1) != null) { return 0; }
  if (sum(1, null) != null) { return 0; }
  return sum(1, 3)!;
}

// case: '?' on optional slices
// exit: 5
fn first(s: ?[]u8): ?[]u8 {
  var t: []u8 = s?;
  return t;
}

fn main(): i64 {
  if (first(null) != null) { return 0; }
  return @as(i64, @len(first("hello")!));
}

// case: only optionals can be tried
// error: '?' needs an optional, but got i64
fn main(): ?i64 {
  return 1?;
}

// case: '?' needs an optional return type
// error: '?' needs function 'main' to return an optional, but it returns i64
fn main(): i64 {
  var a: ?i64 = 1;
  return a?;
}
