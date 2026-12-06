// case: reading an element
// exit: 108
fn main(): i64 {
  var s: []u8 = "Hello";
  return @as(i64, s[2]); // 'l'
}

// case: indexing with a variable
// exit: 111
fn main(): i64 {
  var s: []u8 = "Hello";
  var i: u64 = @as(u64, 4);
  return @as(i64, s[i]); // 'o'
}

// case: indexing with an expression
// exit: 67
fn main(): i64 {
  var s: []u8 = "ABC";
  return @as(i64, s[1 + 1]); // 'C'
}

// case: indexing a string literal
// exit: 99
fn main(): i64 {
  return @as(i64, "abc"[2]); // 'c'
}

// case: indexing a call result
// exit: 66
fn letters(): []u8 {
  return "ABC";
}

fn main(): i64 {
  return @as(i64, letters()[1]); // 'B'
}

// case: indexing a returned slice
// exit: 122
fn letters(): []u8 {
  return "xyz";
}

fn main(): i64 {
  return @as(i64, letters()[2]); // 'z'
}

// case: indexing through a pointer
// exit: 67
fn main(): i64 {
  var s: []u8 = "ABC";
  var p: *[]u8 = &s;
  return @as(i64, p.*[2]); // 'C'
}

// case: taking an element's address
// exit: 66
fn main(): i64 {
  var s: []u8 = "ABC";
  var p: *u8 = &s[1];
  return @as(i64, p.*); // 'B'
}

// case: arithmetic on elements
// exit: 3
fn main(): i64 {
  var s: []u8 = "ad";
  return @as(i64, s[1] - s[0]); // 'd' - 'a'
}

// case: only slices can be indexed
// error: '[]' needs a slice, but got i64
fn main(): i64 {
  var a: i64 = 1;
  return a[0];
}

// case: the index must be an integer
// error: slice index must be an integer, but got []u8
fn main(): i64 {
  var s: []u8 = "a";
  return @as(i64, s[s]);
}

// case: elements have the slice's element type
// error: variable 'x' is i64, but its initializer is u8
fn main(): i64 {
  var s: []u8 = "a";
  var x: i64 = s[0];
  return 0;
}
