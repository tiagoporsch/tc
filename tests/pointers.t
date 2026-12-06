// case: writing through a pointer
// exit: 51
fn multiply_by_17(a: *i64) {
  a.* = a.* * 17;
}

fn main(): i64 {
  var a: i64 = 3;
  multiply_by_17(&a);
  return a;
}

// case: void can't be dereferenced
// error: '.*' needs a pointer, but got void
fn nothing() {}

fn main(): i64 {
  nothing().*;
  return 0;
}

// case: builtin results have no address
// error: can't take the address of this expression
fn main(): i64 {
  var s: []u8 = "a";
  var p: *u64 = &@len(s);
  return 0;
}

// case: builtin results can't be assigned to
// error: can't assign to this expression
fn main(): i64 {
  var s: []u8 = "a";
  @len(s) = @as(u64, 3);
  return 0;
}
