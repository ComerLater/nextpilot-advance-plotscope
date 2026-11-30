#!/usr/bin/env sh
# Git hook 启动门面：找到 Python 后执行 preflightcheck.py。
# 平台与工具根由 check_runtime.bootstrap() 判定，这里只负责拿到解释器。

set -u

ROOT=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd) || exit 0
[ -f "$ROOT/tools/ci/preflightcheck.py" ] || {
    echo "[preflightcheck] 缺少 tools/ci/preflightcheck.py，跳过检查" >&2
    exit 0
}

PYTHON="${PS_PYTHON:-}"
if [ -n "$PYTHON" ] && [ ! -f "$PYTHON" ]; then
    PYTHON=
fi

if [ -z "$PYTHON" ]; then
    if [ -n "${PS_DEPS_ROOT:-}" ]; then
        DEPS_ROOT="$PS_DEPS_ROOT"
    elif [ -n "${USERPROFILE:-}" ]; then
        DEPS_ROOT="$USERPROFILE/.ps-deps"
    else
        DEPS_ROOT="${HOME:-/tmp}/.ps-deps"
    fi
    for candidate in \
        "$DEPS_ROOT/toolchain/python/venv/bin/python" \
        "$DEPS_ROOT/toolchain/python/venv/Scripts/python.exe"; do
        if [ -f "$candidate" ]; then
            PYTHON="$candidate"
            break
        fi
    done
fi

if [ -z "$PYTHON" ]; then
    for candidate in python3 python; do
        if command -v "$candidate" >/dev/null 2>&1; then
            PYTHON="$candidate"
            break
        fi
    done
fi

if [ -z "$PYTHON" ] && command -v py >/dev/null 2>&1; then
    exec py -3 "$ROOT/tools/ci/preflightcheck.py" "$@"
fi

if [ -z "$PYTHON" ]; then
    echo "[preflightcheck] 找不到 Python，跳过检查（安装见 docs/develop/building.md）" >&2
    exit 0
fi

exec "$PYTHON" "$ROOT/tools/ci/preflightcheck.py" "$@"
