#!/usr/bin/env bash
# 在 Xvfb 虚拟显示里真正启动一次原生窗口，验证 WebKitGTK 能加载页面。
# 这一步只用于诊断，不作为发布门槛；失败不阻断。
set -uo pipefail

BIN="${1:?用法: gui-smoke-test.sh <three-city 二进制路径>}"
PORT="${SMOKE_PORT:-18081}"
LOG="$(mktemp)"

if ! command -v xvfb-run >/dev/null 2>&1; then
  echo "xvfb-run 不存在，跳过窗口冒烟测试"
  exit 0
fi

export WEBKIT_DISABLE_COMPOSITING_MODE=1
export WEBKIT_DISABLE_DMABUF_RENDERER=1

set +e
timeout 100 xvfb-run -a -s "-screen 0 1366x860x24" "$BIN" --port "$PORT" >"$LOG" 2>&1
CODE=$?
set -e

echo "--- 窗口进程输出（退出码 $CODE）---"
cat "$LOG"
echo "--- 输出结束 ---"

if grep -q "load-changed: FINISHED" "$LOG"; then
  echo "页面已加载完成（load-changed: FINISHED）"
  if grep -q "游戏世界已初始化完成" "$LOG"; then
    echo "窗口冒烟测试通过：页面加载完成，游戏世界（world + car + renderer）初始化成功"
    exit 0
  fi
  echo "窗口冒烟测试未通过：页面加载完成，但游戏世界未在超时时间内初始化"
  exit 1
fi

echo "窗口冒烟测试未通过：未观察到页面加载完成（仅记录，不阻断发布）"
exit 1
