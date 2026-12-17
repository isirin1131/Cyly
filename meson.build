project('Cyly', 'c',
  version: '0.1.0',
  license: 'Apache-2.0 WITH LLVM-exception',
  license_files: 'LICENSE',
  default_options: ['c_std=c23', 'warning_level=3', 'b_ndebug=if-release'])

src_inc = include_directories('src')

# 第 0 层：纯工具层（彼此独立，对外零依赖）
tool_sources = [
  'src/tool/debug.c',
  'src/tool/utf8.c',
]

cyly_core = static_library('cyly_core',
  tool_sources,
  include_directories: src_inc)

# 仅链接 src/tool/utf8.c，在链接期锁死 utf8 对其他模块零依赖。
test('utf8', executable('utf8_test',
  'tests/utf8_test.c',
  'src/tool/utf8.c',
  include_directories: src_inc))

debug_test = executable('debug_test',
  'tests/debug_test.c',
  'src/tool/debug.c',
  include_directories: src_inc)

python = import('python').find_installation()
ndebug = get_option('b_ndebug')
cyly_debug = ndebug == 'false' or (ndebug == 'if-release' and get_option('buildtype') != 'release')
debug_mode = cyly_debug ? '--expect-debug' : '--expect-release'
test('debug', python, args: [files('tests/debug_test.py'), debug_test, debug_mode])

debug_release_test = executable('debug_release_test',
  'tests/debug_test.c',
  'src/tool/debug.c',
  c_args: ['-DCYLY_DEBUG=0'],
  include_directories: src_inc)
test('debug-release', python, args: [files('tests/debug_test.py'), debug_release_test, '--expect-release'])

# reference/ 下是参考资料（LLVM Kaleidoscope 教程），不参与构建。
