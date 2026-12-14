"""检查命令行诊断、退出码、彩色探测和 stdout/stderr 分离。"""

import errno
import os
from pathlib import Path
import subprocess
import sys
import tempfile


def make_env(**overrides):
    env = os.environ.copy()
    env.pop("NO_COLOR", None)
    env.pop("FORCE_COLOR", None)
    for key, value in overrides.items():
        if value is None:
            env.pop(key, None)
        else:
            env[key] = value
    return env


def run(*args, env=None):
    return subprocess.run(
        [sys.argv[1], *map(str, args)],
        capture_output=True,
        env=make_env() if env is None else env,
    )


def run_with_pty_stderr(*args, env):
    import pty

    master_fd, slave_fd = pty.openpty()
    try:
        proc = subprocess.Popen(
            [sys.argv[1], *map(str, args)],
            stdout=subprocess.PIPE,
            stderr=slave_fd,
            env=env,
        )
    finally:
        os.close(slave_fd)

    chunks = []
    try:
        while True:
            try:
                data = os.read(master_fd, 4096)
            except OSError as exc:
                if exc.errno == errno.EIO:
                    break
                raise
            if not data:
                break
            chunks.append(data)
    finally:
        os.close(master_fd)

    stdout = proc.stdout.read() if proc.stdout is not None else b""
    if proc.stdout is not None:
        proc.stdout.close()
    returncode = proc.wait()
    return returncode, stdout, b"".join(chunks)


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

    # 遵循 CPython 3.13 / no-color.org / force-color.org 环境变量规则。
    forced_one = run(path, env=make_env(FORCE_COLOR="1"))
    assert b"\x1b[" in forced_one.stderr

    forced_zero = run(path, env=make_env(FORCE_COLOR="0"))
    assert b"\x1b[" in forced_zero.stderr  # 非空字符串即生效。

    forced_empty = run(path, env=make_env(FORCE_COLOR=""))
    assert b"\x1b[" not in forced_empty.stderr

    no_color_wins = run(path, env=make_env(NO_COLOR="1", FORCE_COLOR="1"))
    assert b"\x1b[" not in no_color_wins.stderr

    no_color_zero_wins = run(path, env=make_env(NO_COLOR="0", FORCE_COLOR="1"))
    assert b"\x1b[" not in no_color_zero_wins.stderr

    no_color_empty = run(path, env=make_env(NO_COLOR="", FORCE_COLOR="1"))
    assert b"\x1b[" in no_color_empty.stderr

    forced_over_dumb = run(path, env=make_env(FORCE_COLOR="1", TERM="dumb"))
    assert b"\x1b[" in forced_over_dumb.stderr

    # POSIX 伪终端下的真实 TTY 与 TERM 组合。
    if os.name == "posix":
        rc, _, pty_color = run_with_pty_stderr(
            path, env=make_env(TERM="xterm-256color")
        )
        assert rc == 65 and b"\x1b[" in pty_color

        rc, _, pty_dumb = run_with_pty_stderr(path, env=make_env(TERM="dumb"))
        assert rc == 65 and b"\x1b[" not in pty_dumb

        rc, _, pty_empty_term = run_with_pty_stderr(path, env=make_env(TERM=""))
        assert rc == 65 and b"\x1b[" not in pty_empty_term

        rc, _, pty_no_term = run_with_pty_stderr(path, env=make_env(TERM=None))
        assert rc == 65 and b"\x1b[" not in pty_no_term

        rc, _, pty_no_color = run_with_pty_stderr(
            path, env=make_env(TERM="xterm-256color", NO_COLOR="1")
        )
        assert rc == 65 and b"\x1b[" not in pty_no_color

        rc, _, pty_forced_dumb = run_with_pty_stderr(
            path, env=make_env(TERM="dumb", FORCE_COLOR="1")
        )
        assert rc == 65 and b"\x1b[" in pty_forced_dumb

    path.write_bytes(b'print "\\0";')
    escaped = run(path)
    assert escaped.returncode == 0 and not escaped.stderr
