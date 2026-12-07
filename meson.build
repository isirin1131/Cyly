project('Cyly', 'c',
  version: '0.1.0',
  default_options: ['c_std=c11', 'warning_level=3'])

src_inc = include_directories('src')

diag_sources = [
  'src/diag/diag.c',
  'src/diag/fatal.c',
  'src/diag/snippet.c',
  'src/diag/term.c',
  'src/diag/utf8.c',
]

# 前端核心（不含 main），供 cyly 可执行文件和测试共用
cyly_core = static_library('cyly_core',
  diag_sources,
  'src/scanner.c',
  'src/source.c',
  include_directories: src_inc)

cyly = executable('cyly', 'src/main.c',
  link_with: cyly_core,
  include_directories: src_inc)

test('scanner', executable('scanner_test', 'tests/scanner_test.c',
  link_with: cyly_core,
  include_directories: src_inc))

test('source', executable('source_test', 'tests/source_test.c',
  link_with: cyly_core,
  include_directories: src_inc))

diag_test = executable('diag_test', 'tests/diag_test.c',
  link_with: cyly_core,
  include_directories: src_inc)
test('diag', diag_test)

test('source-failures', executable('source_failure_test',
  'tests/source_failure_test.c',
  diag_sources,
  include_directories: src_inc))

python = import('python').find_installation()
test('diag-fatal', python, args: [files('tests/diag_fatal_test.py'), diag_test])
test('cli', python, args: [files('tests/cli_test.py'), cyly])

# reference/ 下是参考资料（LLVM Kaleidoscope 教程），不参与构建。
