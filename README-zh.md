# 城市驾驶 · Three.js City 桌面版

基于 [mauriciopoppe/Three.js-City](https://github.com/mauriciopoppe/Three.js-City) 改造的 Linux 原生窗口版：用 **Go + WebKitGTK 4.1 + GTK3** 包成桌面应用，彻底不依赖浏览器；界面与全部调节面板已中文化；所有资源内嵌进单个可执行文件，离线打开即玩。

## 直接下载（推荐）

去 [Releases](https://github.com/gass88wei/Three.js-City/releases/latest) 下载 `three-city-<版本>-linux-x86_64.tar.gz`：

```bash
tar -xzf three-city-<版本>-linux-x86_64.tar.gz
cd three-city-<版本>-linux-x86_64
./three-city          # 直接运行
./install.sh          # 可选：装进应用菜单（~/.local/bin + .desktop）
```

运行环境（Linux x86_64）：

- 需要 GTK3 与 WebKitGTK 4.1 运行库
  - Ubuntu / Debian：`sudo apt install libwebkit2gtk-4.1-0 libgtk-3-0`
  - 其他发行版：确认已装 `webkit2gtk-4.1` 和 `gtk+-3.0`

## 操作说明

| 操作 | 说明 |
| --- | --- |
| `W` `A` `S` `D` | 前进 / 左转 / 后退 / 右转 |
| `f` | 游戏内切换全屏（HTML5 Fullscreen，会同步到原生窗口） |
| `F11` | 原生窗口切换全屏 |
| `Esc` | 退出全屏 |
| 鼠标左键拖动 / 滚轮 | 旋转、缩放视角 |
| 顶部工具栏 | 切换镜头、保存当前视角（写入 localStorage）、开启体感驾驶（像素差分 / 人脸追踪）、隐藏工具栏 |
| 右上角 `dat.GUI` | 点击展开/收起：音乐、路灯光晕、电线、后期处理（径向模糊）、车辆模型、引擎声音、材质、坐标网格等 |
| 右键（加 `--devtools` 启动时） | 检查元素 / 控制台 |

命令行参数：

```text
--version            打印版本号
--port <端口>         本地资源服务端口，默认 17888（端口被占用会自动换随机端口）
--serve-only         只启动本地资源服务，不开窗口（自动化验证用）
--devtools           启用 WebKit 开发者工具
```

## 相比原版的改动

- **原生窗口**：`main.go` + `webkit.c` 用 GTK3 窗口承载 WebKitGTK 4.1 的 WebView；程序启动时把内嵌资源通过 `127.0.0.1` 本地 HTTP 服务提供，页面内所有相对路径、localStorage、WebGL 贴图、WebAudio 都按同源正常工作。
- **离线化**：删掉失效的 Bootstrap CDN 和 Google Analytics；Bootstrap 2.3.2 样式放到 `boilerplate_lib/vendor/bootstrap/css/`。
- **中文化**：工具栏、加载提示、dat.GUI 全部分组名与标签、WebGL 不支持提示。
- **现代 WebKit 兼容**：`T3/js/compat.js` 补齐已废弃的 `navigator.getUserMedia`、`URL.createObjectURL(MediaStream)` 和 `stream.stop()`，让体感驾驶重新可用；WebGL 检测同时尝试 `webgl` 与 `experimental-webgl`。
- **桌面体验**：`F11`/`Esc` 全屏、窗口标题跟随页面标题、只允许访问本地页面（外部链接拦截）、渲染进程崩溃 2 秒后自动重载、自动放行摄像头/麦克风权限（体感驾驶需要）。
- **WebAudio 自动播放**：关闭 `media-playback-requires-user-gesture`，进游戏直接有背景音乐。

## 本地构建

依赖：Go 1.22+、`gcc`、`pkg-config`、`libwebkit2gtk-4.1-dev`、`libgtk-3-dev`。

```bash
sudo apt install libwebkit2gtk-4.1-dev libgtk-3-dev pkg-config
go build -trimpath -ldflags "-s -w -X main.version=dev" -o three-city .
./three-city --version
./three-city --serve-only --port 18080   # 只验证资源服务
```

## CI 与发布（GitHub Actions）

工作流：`.github/workflows/release.yml`

- `push tag v*`：一次跑完「编译 → 冒烟测试 → 打包 → 上传 artifact → 创建/更新 Release」，同一份代码不重复构建。
- 手动 `workflow_dispatch`：只编译、测试、出包并上传 artifact，不发布，方便验证流程。
- `smoke-test.sh`：无头启动内嵌服务，检查中文文案、确认首页没有外链、逐条请求首页引用的资源、校验关键大文件字节数。
- `gui-smoke-test.sh`：在 Xvfb 里真正启动窗口，观察 `load-changed: FINISHED` 日志（仅诊断，失败不阻断发布）。

发布新版本：

```bash
git tag v1.0.0
git push origin v1.0.0
```

等 Actions 跑完，Release 页面就会出现 `three-city-1.0.0-linux-x86_64.tar.gz` 和 `SHA256SUMS`。

## 目录结构

```text
.
├── main.go / webkit.go / webkit.h / webkit.c   # 桌面启动器
├── go.mod
├── T3/                                         # 游戏本体（已中文化）
├── boilerplate_lib/                            # Three.js r68 等公共库（含本地 Bootstrap）
└── .github/
    ├── workflows/release.yml
    ├── scripts/smoke-test.sh
    ├── scripts/gui-smoke-test.sh
    └── desktop/install.sh
```

## 常见问题

- **窗口打开但黑屏 / WebGL 报错**：部分显卡或虚拟机下 WebKitGTK 的合成模式有问题，试试
  `WEBKIT_DISABLE_COMPOSITING_MODE=1 ./three-city`，或 `WEBKIT_DISABLE_DMABUF_RENDERER=1 ./three-city`。
  也可以加 `--devtools` 右键检查控制台。
- **没有声音**：确认系统有可用的音频输出；WebAudio 已在设置中允许无需手势自动播放。
- **体感驾驶没反应**：会在首次使用时请求摄像头权限，程序会自动允许；虚拟机/远程桌面里没有摄像头则不可用。体感模式原本是为 Chrome 写的，现已做兼容垫片，但不保证所有摄像头都正常。
- **保存的镜头和上次不一样**：localStorage 按 `协议+主机+端口` 隔离，固定使用默认端口 17888 可以保留；若 17888 被占用会自动换随机端口，之前的保存视角就读不到了。

## 原版信息

- 原项目：[mauriciopoppe/Three.js-City](https://github.com/mauriciopoppe/Three.js-City)（MIT 风格的开源许可，见 `License`）
- 原版说明：[README.mdown](README.mdown)
