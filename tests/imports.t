// case: duplicate import
// exit: 3
import "imports/c.t";
import "imports/c.t";
fn main(): i64 {
  return c();
}

// case: same file through different paths
// exit: 3
import "imports/c.t";
import "./imports/../imports/c.t";
fn main(): i64 {
  return c();
}

// case: circular import
// exit: 3
import "imports/a.t";
fn main(): i64 {
  return a() + b();
}

// case: missing file
// error: ^ could not open file
import "imports/nope.t";
fn main(): i64 {
  return 0;
}
