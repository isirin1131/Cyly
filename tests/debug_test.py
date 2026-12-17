"""检查 CYLY_ICE 与 CYLY_ASSERT 在 debug/release 模式下的行为。"""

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


expect_mode = sys.argv[2] if len(sys.argv) > 2 else "--expect-debug"
assert expect_mode in ("--expect-debug", "--expect-release"), expect_mode

ice = run("--ice")
check_aborted(ice)
assert not ice.stdout
assert "cyly: internal error: ".encode() in ice.stderr
assert "debug_test.c:".encode() in ice.stderr
assert ": 坏状态 boom\n".encode() in ice.stderr
assert b"\x1b[" not in ice.stderr

failed_assert = run("--assert")
if expect_mode == "--expect-debug":
    check_aborted(failed_assert)
    assert "断言失败：value != 0\n".encode() in failed_assert.stderr
else:
    assert failed_assert.returncode == 0, failed_assert.returncode
    assert not failed_assert.stdout
    assert not failed_assert.stderr
