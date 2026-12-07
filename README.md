# tc

T compiler. T is my own programming language.

```
fn print(s: []u8): i64 {
  return @syscall(1, 1, &s[0], @len(s));
}

fn main(): i64 {
  print("Hello, World!\n");
  return 0;
}
```

It has a [tree-sitter grammar](https://github.com/tiagoporsch/tree-sitter-t).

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
