project(
  'tc',
  'c',
  default_options: [
    'c_std=c23',
    'warning_level=3'
  ],
)
executable(
  'tc',
  include_directories : include_directories(
    'include',
  ),
  sources : files(
    'src/checker.c',
    'src/generator.c',
    'src/lexer.c',
    'src/main.c',
    'src/parser.c',
    'src/util.c',
  ),
)
