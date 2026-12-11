project(
  'tc',
  'c',
  default_options: [
    'c_std=c23',
    'warning_level=3'
  ],
)
tc = executable(
  'tc',
  include_directories: include_directories('include'),
  sources: files(
    'src/checker.c',
    'src/generator.c',
    'src/lexer.c',
    'src/main.c',
    'src/parser.c',
    'src/util.c',
  ),
)
runner = find_program('tests/run.sh')
foreach name : [
  'booleans',
  'casts',
  'functions',
  'generics',
  'hello',
  'if',
  'imports',
  'indexing',
  'integers',
  'optionals',
  'pointers',
  'slices',
  'syntax',
  'syscall',
  'while',
]
  test(
    name,
    runner,
    args: [ tc, files('tests' / name + '.t') ],
    workdir: meson.current_source_dir() / 'tests',
  )
endforeach
