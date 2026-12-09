# tc

T compiler. T is my own programming language.

```
fn alloc<T>(n: u64): []T {
  return @slice(T, @syscall(9, 0, n * @sizeof(T), 3, 34), n);
}

fn open(path: []u8): ?i64 {
  var descriptor: i64 = @syscall(2, &path[0], 0);
  if (descriptor < 0) { return null; }
  return descriptor;
}

fn read(descriptor: i64, buffer: []u8) {
  @syscall(0, descriptor, &buffer[0], @len(buffer));
}

fn write(descriptor: i64, buffer: []u8) {
  @syscall(1, descriptor, &buffer[0], @len(buffer));
}

fn main(): i32 {
  var descriptor: ?i64 = open("quine.t\0");
  if (descriptor == null) {
    write(1, "error: failed to open file\n");
    return 1;
  }
  var length: i64 = @syscall(8, descriptor!, 0, 2);
  var buffer: []u8 = alloc.<u8>(@as(u64, length));
  @syscall(8, descriptor!, 0, 0);
  read(descriptor!, buffer);
  write(1, buffer);
  return 0;
}
```

Looks nicer with the [tree-sitter grammar](https://github.com/tiagoporsch/tree-sitter-t).

## Notes

These are things that annoyed me during the development of this compiler, so I want to
develop solutions in my language to address these annoyances.

- ~Header files.~ The import system, context-free grammar, and separate parse/check
  stages obsolete them.
- Declaring `StructKind` for every `Struct`.
- `next` members in structs that could appear in "lists".
- ~Storing `char* text` and `size_t length` for strings.~ Strings are not
  null-terminated, but slices with a pointer and a length.
- Not knowing whether a field is optional or not.
- Not knowing which "kinds" use which fields.
