project('Cyly', 'c',
  version: '0.1.0',
  license: 'Apache-2.0 WITH LLVM-exception',
  license_files: 'LICENSE',
  default_options: ['c_std=c23', 'warning_level=3', 'b_ndebug=if-release'])

src_inc = include_directories('src')

# 第 0 层：工具层
tool_sources = [
  'src/tool/debug.c',
  'src/tool/utf8.c',
]

# 核心层（严格单向依赖：tool -> diag -> source）
core_sources = tool_sources + [
  'src/diag.c',
  'src/source.c',
]

cyly_core = static_library('cyly_core',
  core_sources,
  include_directories: src_inc)

executable('cyly',
  'src/main.c',
  link_with: cyly_core,
  include_directories: src_inc)
