// case: write returns the number of bytes written
// output: Hello
// exit: 5
fn main(): i64 {
  var s: []u8 = "Hello";
  return @syscall(1, 1, &s[0], @len(s)); // write(stdout, s)
}

// case: writing an empty string
// exit: 0
fn main(): i64 {
  var s: []u8 = "";
  return @syscall(1, 1, &s[0], @len(s));
}

// case: errors are returned as negative numbers
// exit: 9
fn main(): i64 {
  var s: []u8 = "x";
  return -@syscall(1, 99, &s[0], @len(s)); // EBADF
}

// case: syscalls without arguments
// exit: 1
fn main(): i64 {
  var pid: i64 = @syscall(39); // getpid
  return pid / pid;
}

// case: exit
// exit: 42
fn main(): i64 {
  var result: i64 = @syscall(60, 42);
  return 0;
}

// case: the number plus 6 arguments is the maximum
// exit: 0
fn main(): i64 {
  var pid: i64 = @syscall(39, 0, 0, 0, 0, 0, 0);
  return 0;
}

// case: too many arguments
// error: '@syscall' takes at most 7 arguments, but got 8
fn main(): i64 {
  return @syscall(1, 2, 3, 4, 5, 6, 7, 8);
}

// case: at least the number is needed
// error: expected an expression
fn main(): i64 {
  return @syscall();
}

// case: slices aren't arguments
// error: '@syscall' arguments must be integers or pointers, but got []u8
fn main(): i64 {
  return @syscall(1, 1, "a", 1);
}

// case: void isn't an argument
// error: '@syscall' arguments must be integers or pointers, but got void
fn nothing() {}

fn main(): i64 {
  return @syscall(nothing());
}

// case: the result can't be ignored
// error: value of type i64 is ignored
fn main(): i64 {
  @syscall(39);
  return 0;
}
