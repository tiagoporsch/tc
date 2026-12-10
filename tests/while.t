// case: counting loop
// exit: 55
fn main(): i64 {
  var i: i64 = 1;
  var sum: i64 = 0;
  while (i <= 10) {
    sum = sum + i;
    i = i + 1;
  }
  return sum;
}

// case: false condition skips the body
// exit: 3
fn main(): i64 {
  var a: i64 = 3;
  while (false) {
    a = 0;
  }
  return a;
}

// case: returning from inside a loop
// exit: 7
fn main(): i64 {
  var i: i64 = 0;
  while (true) {
    if (i == 7) {
      return i;
    }
    i = i + 1;
  }
  return 0;
}

// case: nested loops
// exit: 12
fn main(): i64 {
  var count: i64 = 0;
  var i: i64 = 0;
  while (i < 3) {
    var j: i64 = 0;
    while (j < 4) {
      count = count + 1;
      j = j + 1;
    }
    i = i + 1;
  }
  return count;
}

// case: variables in the body are initialized every iteration
// exit: 4
fn main(): i64 {
  var i: i64 = 0;
  var last: i64 = 0;
  while (i < 4) {
    var x: i64 = 0;
    x = x + 1;
    last = last + x;
    i = i + 1;
  }
  return last;
}

// case: calls and '?' inside a loop keep the stack balanced
// exit: 100
fn add(a: i64, b: i64): i64 {
  return a + b;
}

fn sum(n: ?i64): ?i64 {
  var i: i64 = 0;
  var total: i64 = 0;
  while (i < n?) {
    total = add(total, 1);
    i = i + 1;
  }
  return total;
}

fn main(): i64 {
  if (sum(null) != null) {
    return 0;
  }
  return sum(100)!;
}

// case: 'while' needs a bool condition
// error: 'while' needs a bool condition, but got i64
fn main(): i64 {
  while (1) {
  }
  return 0;
}

// case: a loop doesn't count as returning
// error: function 'main' doesn't return a value on every path
fn main(): i64 {
  while (true) {
    return 1;
  }
}

// case: break leaves the loop
// exit: 5
fn main(): i64 {
  var i: i64 = 0;
  while (true) {
    if (i == 5) {
      break;
    }
    i = i + 1;
  }
  return i;
}

// case: continue skips the rest of the body
// exit: 25
fn main(): i64 {
  var i: i64 = 0;
  var sum: i64 = 0;
  while (i < 10) {
    i = i + 1;
    if (i / 2 * 2 == i) {
      continue;
    }
    sum = sum + i;
  }
  return sum;
}

// case: break and continue target the innermost loop
// exit: 6
fn main(): i64 {
  var count: i64 = 0;
  var i: i64 = 0;
  while (i < 3) {
    i = i + 1;
    var j: i64 = 0;
    while (true) {
      j = j + 1;
      if (j == 2) {
        continue;
      }
      if (j > 3) {
        break;
      }
      count = count + 1;
    }
  }
  return count;
}

// case: break after a nested loop targets the outer loop
// exit: 4
fn main(): i64 {
  var i: i64 = 0;
  while (true) {
    var j: i64 = 0;
    while (j < 2) {
      j = j + 1;
    }
    i = i + j;
    if (i >= 4) {
      break;
    }
  }
  return i;
}

// case: break outside a loop
// error: 'break' needs to be inside a loop
fn main(): i64 {
  break;
  return 0;
}

// case: continue outside a loop
// error: 'continue' needs to be inside a loop
fn main(): i64 {
  if (true) {
    continue;
  }
  return 0;
}
