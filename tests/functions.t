// case: calling a void function
// exit: 3
fn nothing() {
  return;
}

fn main(): i64 {
  nothing();
  return 3;
}

// case: void calls as statements
// exit: 7
fn nothing() {}

fn ignore(s: []u8, x: i64) {
  nothing();
  return;
}

fn main(): i64 {
  nothing();
  ignore("ab", 1);
  nothing();
  return 7;
}

// case: calls nested in arguments
// exit: 28
fn three(): i64 {
  return 3;
}

fn five_letters(): []u8 {
  return "abcde";
}

fn combine(a: i64, s: []u8, b: i64): i64 {
  return a * 10 + @as(i64, @len(s)) - b;
}

fn main(): i64 {
  return combine(three(), five_letters(), three() + three() + 1); // 30 + 5 - 7
}

// case: parameters of different sizes
// exit: 47
fn combine(a: i64, s: []u8, b: u8): i64 {
  return a + @as(i64, @len(s)) * 10 + @as(i64, b);
}

fn main(): i64 {
  return combine(2, "abcd", @as(u8, 5)); // 2 + 40 + 5
}

// case: narrow parameters around a slice
// exit: 6
fn sum(a: u8, s: []u8, b: i8): i64 {
  return @as(i64, a) + @as(i64, @len(s)) + @as(i64, b);
}

fn main(): i64 {
  return sum(@as(u8, 1), "abcd", @as(i8, 1));
}

// case: locals of different sizes
// exit: 21
fn main(): i64 {
  var a: u8 = @as(u8, 1);
  var s: []u8 = "abcdef";
  var b: i16 = @as(i16, 2);
  var t: []u8 = s;
  var c: i64 = 3;
  return @as(i64, a) + @as(i64, b) + c + @as(i64, @len(s)) + @as(i64, @len(t)) + 3;
}

// case: void can't initialize a variable
// error: variable 'x' is i64, but its initializer is void
fn nothing() {}

fn main(): i64 {
  var x: i64 = nothing();
  return 0;
}

// case: returning void from a non-void function
// error: function 'main' returns i64, but this returns void
fn nothing() {}

fn main(): i64 {
  return nothing();
}

// case: bare return in a non-void function
// error: function 'f' returns i64, but this returns void
fn f(): i64 {
  return;
}

fn main(): i64 {
  return 0;
}

// case: returning a value from a void function
// error: function 'f' returns void, but this returns i64
fn f() {
  return 1;
}

fn main(): i64 {
  return 0;
}

// case: values can't be ignored
// error: value of type i64 is ignored
fn main(): i64 {
  1;
  return 0;
}

// case: void can't be negated
// error: '-' needs an integer operand, but got void
fn nothing() {}

fn main(): i64 {
  -nothing();
  return 0;
}
