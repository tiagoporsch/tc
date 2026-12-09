// case: if taken
// exit: 1
fn main(): i64 {
  if (1 < 2) {
    return 1;
  }
  return 0;
}

// case: if not taken
// exit: 0
fn main(): i64 {
  if (2 < 1) {
    return 1;
  }
  return 0;
}

// case: else
// exit: 2
fn main(): i64 {
  if (false) {
    return 1;
  } else {
    return 2;
  }
}

// case: else if chains
// exit: 3
fn classify(x: i64): i64 {
  if (x < 0) {
    return 1;
  } else if (x == 0) {
    return 2;
  } else {
    return 3;
  }
}

fn main(): i64 {
  return classify(-5) * 100 + classify(0) * 10 + classify(5) - 120; // 123 - 120
}

// case: execution continues after the if
// exit: 7
fn main(): i64 {
  var x: i64 = 3;
  if (x == 3) {
    x = x + 4;
  }
  return x;
}

// case: nested ifs
// exit: 4
fn main(): i64 {
  var a: bool = true;
  var b: bool = false;
  if (a) {
    if (b) {
      return 3;
    } else {
      return 4;
    }
  }
  return 5;
}

// case: recursion
// exit: 120
fn factorial(n: i64): i64 {
  if (n <= 1) {
    return 1;
  }
  return n * factorial(n - 1);
}

fn main(): i64 {
  return factorial(5);
}

// case: variables in branches are scoped to the branch
// error: 'y' is not declared
fn main(): i64 {
  if (true) {
    var y: i64 = 1;
  }
  return y;
}

// case: the same name can be declared in both branches
// exit: 2
fn main(): i64 {
  var r: i64 = 0;
  if (false) {
    var y: i64 = 1;
    r = y;
  } else {
    var y: i64 = 2;
    r = y;
  }
  return r;
}

// case: the condition must be a bool
// error: 'if' needs a bool condition, but got i64
fn main(): i64 {
  if (1) {
    return 1;
  }
  return 0;
}

// case: braces are required
// error: expected {
fn main(): i64 {
  if (true) return 1;
  return 0;
}

// case: an if without else doesn't return on every path
// error: function 'main' doesn't return a value on every path
fn main(): i64 {
  if (true) {
    return 1;
  }
}

// case: an if-else returns on every path if both branches do
// exit: 1
fn main(): i64 {
  if (true) {
    return 1;
  } else {
    return 2;
  }
}

// case: else if without a final else doesn't return on every path
// error: function 'main' doesn't return a value on every path
fn main(): i64 {
  if (true) {
    return 1;
  } else if (false) {
    return 2;
  }
}

// case: parentheses are required
// error: expected (
fn main(): i64 {
  if true {
    return 1;
  }
  return 0;
}
