"""检查 fatalError / fatalOom / CYLY_ICE / CYLY_UNREACHABLE / CYLY_ASSERT 的退出行为。"""

import os
import signal
import subprocess
import sys


def run(mode):
    return subprocess.run([sys.argv[1], mode], capture_output=True)


def check_aborted(proc):
    if os.name == "nt":
        assert proc.returncode != 0
    else:
        assert proc.returncode == -signal.SIGABRT, proc.returncode


fatal = run("--fatal")
assert fatal.returncode == 64 and not fatal.stdout
assert fatal.stderr == "cyly: fatal: 致命参数错误 42\n".encode()

oom = run("--oom")
assert oom.returncode == 70 and not oom.stdout
assert oom.stderr == "cyly: fatal: 内存不足\n".encode()

ice = run("--ice")
check_aborted(ice)
assert not ice.stdout
assert "cyly: internal error: ".encode() in ice.stderr
assert "diag_test.c:".encode() in ice.stderr
assert ": 坏状态 boom\n".encode() in ice.stderr

unreach = run("--unreachable")
check_aborted(unreach)
assert "执行到不可达分支\n".encode() in unreach.stderr

failed_assert = run("--assert")
check_aborted(failed_assert)
assert "断言失败：value != 0\n".encode() in failed_assert.stderr
