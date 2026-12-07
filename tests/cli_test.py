"""检查命令行诊断、退出码和 stdout/stderr 分离。"""

from pathlib import Path
import subprocess
import sys
import tempfile


def run(*args):
    return subprocess.run([sys.argv[1], *map(str, args)], capture_output=True)


usage = run()
assert usage.returncode == 64 and not usage.stdout
assert "cyly: error: 用法：cyly <path>".encode() in usage.stderr

with tempfile.TemporaryDirectory(prefix="cyly-cli-") as directory:
    path = Path(directory) / "input.cy"
    missing = run(path)
    assert missing.returncode == 74 and not missing.stdout
    assert "error: 无法打开源文件".encode() in missing.stderr

    path.write_bytes(b'print "ok";\n')
    valid = run(path)
    assert valid.returncode == 0 and not valid.stderr and valid.stdout

    path.write_bytes(b'\xef\xbb\xbfprint 1;\r\n \x00')
    nul = run(path)
    assert nul.returncode == 65 and not nul.stdout
    assert ":2:2: error: 源文件包含实际 NUL 字节".encode() in nul.stderr

    path.write_bytes(b'\xef\xbb\xbf@\r\n  "\\q";\nprint 1;')
    invalid = run(path)
    assert invalid.returncode == 65
    assert ":1:1: error: 非法字符".encode() in invalid.stderr
    assert b" 1 | @\n   | ^\n" in invalid.stderr
    assert ":2:3: error: 未知的转义序列".encode() in invalid.stderr
    assert b' 2 |   "\\q";\n   |   ^~~~\n' in invalid.stderr
    assert b"\x1b[" not in invalid.stderr  # 非 TTY 管道不输出 ANSI 颜色。
    assert invalid.stderr.count(b": error: ") == 2
    assert b"'print'" in invalid.stdout  # 错误之后仍继续扫描。
    assert b"error:" not in invalid.stdout and b"\\q" not in invalid.stdout

    path.write_bytes(b'print "\\0";')
    escaped = run(path)
    assert escaped.returncode == 0 and not escaped.stderr
