#!/usr/bin/env bash
# 在 Xvfb 虚拟显示里真正启动一次原生窗口，验证 WebKitGTK 能加载页面并完成游戏世界初始化。
# 这一步只用于诊断，不作为发布门槛（工作流里 continue-on-error）。
set -uo pipefail

BIN="${1:?用法: gui-smoke-test.sh <three-city 二进制路径>}"
PORT="${SMOKE_PORT:-18081}"
LOG="$(mktemp)"
TIMEOUT="${GUI_SMOKE_TIMEOUT:-100}"

if ! command -v xvfb-run >/dev/null 2>&1; then
  echo "xvfb-run 不存在，跳过窗口冒烟测试"
  exit 0
fi

export WEBKIT_DISABLE_COMPOSITING_MODE=1
export WEBKIT_DISABLE_DMABUF_RENDERER=1

XVFB_PID=""
xvfb-run -a -s "-screen 0 1366x860x24" "$BIN" --port "$PORT" >"$LOG" 2>&1 &
XVFB_PID=$!

FOUND_READY=0
ELAPSED=0
for _ in $(seq 1 "$TIMEOUT"); do
  if grep -q "ready: 游戏世界已初始化完成" "$LOG" 2>/dev/null; then
    FOUND_READY=1
    break
  fi
  if ! kill -0 "$XVFB_PID" 2>/dev/null; then
    break
  fi
  sleep 1
  ELAPSED=$((ELAPSED + 1))
done

# 收掉 xvfb-run 及其子进程
pkill -TERM -P "$XVFB_PID" 2>/dev/null || true
kill -TERM "$XVFB_PID" 2>/dev/null || true
sleep 1
pkill -KILL -P "$XVFB_PID" 2>/dev/null || true
kill -KILL "$XVFB_PID" 2>/dev/null || true
wait "$XVFB_PID" 2>/dev/null || true

echo "--- 窗口进程输出（等待 ${ELAPSED}s）---"
cat "$LOG"
echo "--- 输出结束 ---"

if [ "$FOUND_READY" = "1" ]; then
  echo "窗口冒烟测试通过：页面加载完成，游戏世界（world + car + renderer）初始化成功"
  exit 0
fi

if grep -q "load-changed: FINISHED" "$LOG"; then
  echo "窗口冒烟测试未通过：页面加载完成，但游戏世界未在 ${TIMEOUT}s 内初始化"
else
  echo "窗口冒烟测试未通过：未观察到页面加载完成"
fi
grep -q "pageerror" "$LOG" && echo "检测到页面 JS 异常，见上方日志"
exit 1
