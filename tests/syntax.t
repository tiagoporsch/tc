// case: comments
// exit: 6
fn main(): i64 { // a comment after code
  // "//" inside a string literal is not a comment:
  var s: []u8 = "a // b";
  return @as(i64, @len(s));
}
// a comment on the last line of the case

// case: string escapes are one byte each
// exit: 5
fn main(): i64 {
  var s: []u8 = "a\n\t\0\\";
  return @as(i64, @len(s));
}

// case: escaped quotes
// exit: 3
fn main(): i64 {
  return @as(i64, @len("\"a\""));
}

// case: empty string
// exit: 0
fn main(): i64 {
  return @as(i64, @len(""));
}

// case: 'as' is not a keyword
// exit: 1
fn main(): i64 {
  var as: i64 = 1;
  return as;
}

// case: invalid escape sequence
// error: invalid escape sequence
fn main(): i64 {
  var s: []u8 = "\q";
  return 0;
}

// case: unterminated string literal
// error: unterminated string literal
fn main(): i64 {
  var s: []u8 = "abc;
  return 0;
}

// case: unknown builtin
// error: unknown builtin
fn main(): i64 {
  return @foo(1);
}

// case: lexer errors show the position
// error: :4:   var s: []u8 = "\q";
fn main(): i64 {
  var s: []u8 = "\q";
  return 0;
}

// case: parser errors show the position
// error: :4:   return );
fn main(): i64 {
  return );
}

// case: checker errors show the position
// error: :4:   return 1 + true;
fn main(): i64 {
  return 1 + true;
}
