#!/usr/bin/env bash
# 把 three-city 装进当前用户目录，并在应用菜单里创建入口（无需 root）
set -euo pipefail

cd "$(dirname "$0")"

BIN_DIR="${HOME}/.local/bin"
APP_DIR="${HOME}/.local/share/applications"

if [ ! -f ./three-city ]; then
  echo "找不到 ./three-city，请在解压后的目录内运行本脚本" >&2
  exit 1
fi

mkdir -p "$BIN_DIR" "$APP_DIR"
install -m 755 ./three-city "$BIN_DIR/three-city"

cat > "$APP_DIR/three-city.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=城市驾驶
Name[en]=Three.js City
Comment=Three.js 3D 城市驾车（原生窗口版）
Exec=${BIN_DIR}/three-city
Icon=applications-games
Terminal=false
Categories=Game;Simulation;
EOF

echo "已安装可执行文件：${BIN_DIR}/three-city"
echo "已创建桌面菜单项：${APP_DIR}/three-city.desktop"
echo "如果 ${BIN_DIR} 不在 PATH 中，请把下面这行加入 ~/.bashrc："
echo "  export PATH=\"\$HOME/.local/bin:\$PATH\""
