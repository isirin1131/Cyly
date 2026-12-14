project('Cyly', 'c',
  version: '0.1.0',
  license: 'Apache-2.0 WITH LLVM-exception',
  license_files: 'LICENSE',
  default_options: ['c_std=c23', 'warning_level=3', 'b_ndebug=if-release'])

src_inc = include_directories('src')

# 第 0 层：纯工具层（彼此独立，对外零依赖）
tool_sources = [
  'src/tool/debug.c',
  'src/tool/term.c',
  'src/tool/utf8.c',
]

# 第 1A 层：源码管理（span / 纯内存仓库 / 磁盘加载；只依赖 tool/）
source_sources = [
  'src/source/span.c',
  'src/source/source.c',
  'src/source/load.c',
]

# 第 1B & 第 2 层：纯诊断收集（只依 span + debug）与终端渲染（依 diag + source + tool）
diag_sources = [
  'src/diag/diag.c',
  'src/diag/render.c',
]

# 前端核心（不含 main），供 cyly 可执行文件和测试共用
cyly_core = static_library('cyly_core',
  tool_sources,
  source_sources,
  diag_sources,
  'src/scanner.c',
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
test('diag', diag_test, env: ['NO_COLOR=', 'FORCE_COLOR='])

# 仅链接 tool_sources 与 span.c，在链接期锁死 source/ 对 diag/ 零依赖。
test('source-failures', executable('source_failure_test',
  'tests/source_failure_test.c',
  'src/source/span.c',
  tool_sources,
  include_directories: src_inc))

python = import('python').find_installation()
ndebug = get_option('b_ndebug')
cyly_debug = ndebug == 'false' or (ndebug == 'if-release' and get_option('buildtype') != 'release')
debug_mode = cyly_debug ? '--expect-debug' : '--expect-release'
test('debug', python, args: [files('tests/debug_test.py'), diag_test, debug_mode])

diag_release_test = executable('diag_release_test', 'tests/diag_test.c',
  c_args: ['-DCYLY_DEBUG=0'],
  link_with: cyly_core,
  include_directories: src_inc)
test('debug-release', python, args: [files('tests/debug_test.py'), diag_release_test, '--expect-release'])

test('cli', python, args: [files('tests/cli_test.py'), cyly])

# reference/ 下是参考资料（LLVM Kaleidoscope 教程），不参与构建。
