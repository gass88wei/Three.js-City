#!/usr/bin/env bash
# 无头冒烟测试：验证内嵌资源服务、中文化页面、关键数据文件完整性
set -euo pipefail

BIN="${1:?用法: smoke-test.sh <three-city 二进制路径>}"
PORT="${SMOKE_PORT:-18080}"
LOG="$(mktemp)"

"$BIN" --serve-only --port "$PORT" >"$LOG" 2>&1 &
PID=$!
trap 'kill "$PID" 2>/dev/null || true; rm -f "$LOG"' EXIT

READY=0
for _ in $(seq 1 40); do
  if curl -fsS "http://127.0.0.1:${PORT}/__health" >/dev/null 2>&1; then
    READY=1
    break
  fi
  sleep 0.25
done
if [ "$READY" != "1" ]; then
  echo "::error::本地资源服务未就绪"
  cat "$LOG"
  exit 1
fi

python3 - "$PORT" <<'PY'
import re
import sys
import urllib.parse
import urllib.request

port = sys.argv[1]
base = f"http://127.0.0.1:{port}"


def get(path):
    with urllib.request.urlopen(base + path, timeout=20) as resp:
        return resp.status, resp.read()


status, raw = get("/T3/")
assert status == 200, f"首页状态码 {status}"
html = raw.decode("utf-8")

# 1) 中文化检查
for text in ["城市驾车", "显示工具栏", "保存镜头", "体感驾驶", "隐藏工具栏", "正在加载纹理"]:
    source = html
    if text == "正在加载纹理":
        _, js = get("/T3/js/angularT3/app.js")
        source = js.decode("utf-8")
    assert text in source, f"缺少中文文案: {text}"

# 2) 离线检查：不应残留外部 CDN / 统计脚本
for bad in ["netdna.bootstrapcdn.com", "google-analytics.com", "//www.google"]:
    assert bad not in html, f"首页仍引用外部资源: {bad}"

# 3) 首页引用的每个本地资源都必须 200
refs = re.findall(r'(?:src|href)="([^"#]+)"', html)
failed = []
checked = 0
for ref in refs:
    if ref.startswith(("http://", "https://", "//")):
        failed.append((ref, "存在外链"))
        continue
    url = urllib.parse.urljoin(base + "/T3/", ref)
    try:
        with urllib.request.urlopen(url, timeout=20) as resp:
            if resp.status != 200:
                failed.append((ref, resp.status))
            checked += 1
    except Exception as exc:  # noqa: BLE001
        failed.append((ref, str(exc)))
assert not failed, f"页面引用资源不可用: {failed}"

# 4) 运行时才加载的关键资源与完整性（字节数对齐原始仓库）
critical = {
    "/T3/js/compat.js": None,
    "/T3/js/Application.js": None,
    "/T3/obj/Skyline.body.js": 390337,
    "/T3/obj/Skyline.interior.js": 310550,
    "/T3/obj/Skyline.tire.js": 703571,
    "/T3/obj/tree-leaves.js": 114949,
    "/T3/sounds/bg_menu.ogg": 3706618,
    "/T3/sounds/alternator_whine.wav": 699008,
    "/T3/sounds/engine_2.wav": 95404,
    "/T3/sounds/engine_3.mp3": 47666,
    "/T3/images/textures/marble.jpg": 100614,
    "/T3/images/cube/ice/posx.jpg": None,
    "/boilerplate_lib/vendor/three.js/three.68.min.js": None,
    "/boilerplate_lib/vendor/bootstrap/css/bootstrap.min.css": 106015,
    "/boilerplate_lib/vendor/bootstrap/css/bootstrap-responsive.min.css": 16849,
}
for path, size in critical.items():
    st, data = get(path)
    assert st == 200 and len(data) > 0, f"{path} 获取失败"
    if size is not None:
        assert len(data) == size, f"{path} 大小不符: {len(data)} != {size}"

print(f"页面引用的 {checked} 个资源全部 200，{len(critical)} 个运行时关键资源校验通过")
PY

echo "冒烟测试通过"
