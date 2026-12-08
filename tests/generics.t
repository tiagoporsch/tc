// case: a generic function
// exit: 42
fn identity<T>(x: T): T {
  return x;
}

fn main(): i64 {
  return identity.<i64>(42);
}

// case: type arguments are used for the arithmetic
// exit: 44
fn add<T>(a: T, b: T): T {
  return a + b;
}

fn main(): i64 {
  return add.<u8>(200, 100); // 300 wraps to 44
}

// case: different type arguments
// exit: 47
fn add<T>(a: T, b: T): T {
  return a + b;
}

fn main(): i64 {
  return add.<u8>(200, 100) + add.<i64>(200, 100) - 297; // 44 + 300 - 297
}

// case: the same type arguments twice
// exit: 7
fn identity<T>(x: T): T {
  return x;
}

fn main(): i64 {
  return identity.<i64>(3) + identity.<i64>(4);
}

// case: compound type arguments
// exit: 3
fn identity<T>(x: T): T {
  return x;
}

fn main(): i64 {
  identity.<?*[]u8>(null);
  return @as(i64, @len(identity.<[]u8>("abc")));
}

// case: several type parameters
// exit: 5
fn second<A, B>(a: A, b: B): B {
  return b;
}

fn main(): i64 {
  return @as(i64, @len(second.<i64, []u8>(1, "hello")));
}

// case: generic functions without value parameters
// exit: 4
fn size<T>(): u64 {
  return @sizeof(T);
}

fn main(): i64 {
  return @as(i64, size.<i32>());
}

// case: generic functions calling generic functions
// exit: 10
fn identity<T>(x: T): T {
  return x;
}

fn twice<T>(x: T): T {
  return identity.<T>(x) + identity.<T>(x);
}

fn main(): i64 {
  return twice.<u8>(133); // 266 wraps to 10
}

// case: recursive generic functions
// exit: 1
fn recurse<T>(x: T): T {
  return x;
  return recurse.<T>(x);
}

fn main(): i64 {
  return recurse.<i64>(1);
}

// case: instances don't share variables
// exit: 3
fn length<T>(x: []T): u64 {
  var n: u64 = @len(x);
  return n;
}

fn main(): i64 {
  var a: []u8 = "abc";
  var b: []i64 = @slice(i64, 0, 2);
  return @as(i64, length.<u8>(a) + length.<i64>(b) - length.<i64>(b));
}

// case: @sizeof
// exit: 30
fn main(): i64 {
  return @as(i64, @sizeof(u16) + @sizeof([]u8) + @sizeof(?i32)); // 2 + 16 + 12
}

// case: @slice
// exit: 3
fn main(): i64 {
  var t: []i64 = @slice(i64, 0, 3);
  return @as(i64, @len(t));
}

// case: alloc and new
// exit: 45
fn alloc<T>(n: u64): []T {
  return @slice(T, @syscall(9, 0, n * @sizeof(T), 3, 34), n);
}

fn new<T>(): *T {
  var s: []T = alloc.<T>(1);
  return &s[0];
}

fn main(): i64 {
  var a: []i64 = alloc.<i64>(3);
  a[0] = 10;
  a[1] = 20;
  a[2] = 15;
  var p: *[]i64 = new.<[]i64>();
  p.* = a;
  return p.*[0] + p.*[1] + p.*[2];
}

// case: unused generic functions aren't checked
// exit: 0
fn broken<T>(): T {
  return "not a T";
}

fn main(): i64 {
  return 0;
}

// case: errors in generic functions show up when they're used
// error: function 'broken' returns i64, but this returns []u8
fn broken<T>(): T {
  return "not a T";
}

fn main(): i64 {
  return broken.<i64>();
}

// case: generic functions need type arguments
// error: 'identity' takes 1 type arguments, but got 0
fn identity<T>(x: T): T {
  return x;
}

fn main(): i64 {
  return identity(1);
}

// case: other functions take no type arguments
// error: 'main' takes 0 type arguments, but got 1
fn main(): i64 {
  return main.<i64>();
}

// case: type arguments must be types
// error: expected a type
fn identity<T>(x: T): T {
  return x;
}

fn main(): i64 {
  return identity.<1>(1);
}

// case: type arguments must be followed by arguments
// error: expected (
fn identity<T>(x: T): T {
  return x;
}

fn main(): i64 {
  return identity.<i64>;
}

// case: arguments are checked against the instance
// error: parameter 'x' of 'identity' is u8, but the argument is []u8
fn identity<T>(x: T): T {
  return x;
}

fn main(): i64 {
  return identity.<u8>("a");
}

// case: type names aren't values
// error: 'u8' is not a variable
fn main(): i64 {
  var x: i64 = u8;
  return 0;
}

// case: type parameters only exist in their function
// error: 'T' is not declared
fn f(x: T) {}

fn main(): i64 {
  return 0;
}

// case: only types can be used as types
// error: 'main' is not a type
fn main(): i64 {
  var x: main = 1;
  return 0;
}

// case: @sizeof needs a type
// error: expected a type
fn main(): i64 {
  return @as(i64, @sizeof(1));
}

// case: @slice needs an integer address
// error: '@slice' needs an integer address, but got []u8
fn main(): i64 {
  var s: []u8 = @slice(u8, "a", 1);
  return 0;
}
