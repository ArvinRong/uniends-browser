<img src="packaging/uniends-browser.png" width="84" alt="Uniends Browser">

# Uniends Browser

**为 BlackBerry Q10 和 Classic（Q20）开发的 WebKit 浏览器。** 支持实体键盘、触屏和 Classic 触摸板。

[English](README.md) · 简体中文 · [安装教程](docs/INSTALL.zh-CN.md) · [从源码构建](docs/BUILD.md) · [更新记录](CHANGELOG.md)

**0.14.22.216 · 实验版 · BlackBerry 10.3.3 · ARMv7**

浏览器采用独立的 Cascades 应用，保留系统自带浏览器。地址栏位于屏幕底部，左侧菜单管理标签页、书签和历史，右侧菜单提供页面操作。

### Classic（Q20）实机截图

| 底部地址栏 | 左侧标签与收藏 | 右侧页面操作 |
| :---: | :---: | :---: |
| ![浏览 Example Domain，底部地址栏已选中](docs/screenshots/classic-toolbar.png) | ![书签、历史、隐身模式与标签页](docs/screenshots/classic-tabs.png) | ![电脑版、页面缩放及下载](docs/screenshots/classic-actions.png) |

## 让 Agent 帮你构建

用 GitHub 的 **Code → Download ZIP** 下载源码并解压，或克隆仓库。用有本机终端权限的 Agent 打开包含 [AGENTS.md](AGENTS.md) 的目录，直接说下面这句话即可。

> 帮我编译生成 BAR。

如果工具没有自动读取仓库说明，可以说「先读根目录的 AGENTS.md，按完整源码流程构建并校验 BAR」。也可以一次完成构建和安装，把下方占位符换成手机当前的 Wi‑Fi IP。

> 参考 AGENTS.md，帮我编译生成 BAR，校验通过后通过 Wi‑Fi 安装到我的黑莓手机并启动。手机 IP 是〈手机 Wi‑Fi IPv4〉。

### 构建环境

| 方案 | 验证情况 | 使用方式 |
| --- | --- | --- |
| Windows + WSL2 Ubuntu 24.04（x86-64） | **已验证，默认推荐** | 两边共用一份源码，通过 WSL 挂载路径读取 Windows SDK。 |
| Windows + Ubuntu 24.04 虚拟机（x86-64） | 可选，未验证 | 将 SDK 目录挂载到虚拟机，在虚拟机的 Linux 磁盘上编译。 |
| Windows + 独立 Ubuntu 24.04 主机（x86-64） | 可选，未验证 | 两台机器使用同一份源码，将 Linux 构建产物传回 Windows。 |

Linux 负责编译交叉工具链、依赖库和 WPE WebKit，Windows 负责编译 Cascades 界面、打包 BAR 和安装。已有校验通过的 BAR 时，仅用 Windows 即可安装，无需 WSL。

如需尝试[非 WSL 方案](docs/BUILD.md#build-environments)，请告诉 Agent 使用哪台虚拟机或主机，以及该环境中 SDK 的挂载路径。两端使用同一个源码 ZIP 或同一提交。将 Linux 生成的 `out/host-deps/`、`out/runtime/`、`out/engine.sha256` 和 `out/trust.sha256` 一起按原路径复制到干净的 Windows 源码目录，再打包校验。

- **电脑**需准备 PowerShell 7、Python 3.9 或更高版本和自备的 Windows 版 BB10 Native SDK（target 10.3.1.995、host 10.3.1.12，含兼容的 Java 环境）。Agent 会检查环境并下载校验公开构建依赖。首次编译可能需要数小时。仅构建时无需连接手机。
- **交付**包括 `out/` 下未签名 BAR 的完整路径、版本、大小和 SHA-256。请保留校验值，方便稍后安装。
- **安装**时将电脑和手机接入同一可信局域网，在手机开启开发模式并解锁。在「设置 → 关于 → 网络」查看 Wi‑Fi 地址。只在电脑上的交互窗口输入开发模式密码，核对型号和 IP 后确认。不要把密码发给 Agent。旧版 WPE FCC Lab 与本应用 ID 相同，更新前先保存页面。

## 手动构建与安装

本仓库提供源码与构建脚本。请自备 BlackBerry 10 SDK，构建**用于开发模式安装的未签名 BAR**。仓库不附带 SDK、预编译安装包或签名密钥，也不提供代签服务。分发构建产物前请先阅读[源码与运行时审查说明](docs/DISTRIBUTION.md)。

- **安装开发版**：核对对应 BAR 的 SHA-256，按[安装教程](docs/INSTALL.zh-CN.md)操作。设备需要允许安装未签名开发包。
- **自行构建**：另行准备 BB10 SDK，先[准备工具链和依赖库](docs/DEPENDENCIES.md)，再[编译 WebKit 并打包](docs/BUILD.md)。

| 操作 | 使用方法 |
| --- | --- |
| 访问网页 | 点击屏幕底部网址条，输入网址后按回车或 **Go**。 |
| 浏览宽页面 | 默认使用移动模式。双指放大只改变可见区域，右侧菜单的页面缩放会改变排版。 |
| 选择文字 | 长按正文选词，拖动屏幕上的手柄调整选区。输入框首次点击聚焦，再次点击定位光标。 |
| Classic 触摸板滚动 | 指针到达页面边缘后继续滑动，快划滚动更远。在底边按下触摸板进入工具栏。 |
| Classic 触摸板编辑 | 输入框内左右移动光标，长按进入选字。正文中长按选词，再用手指拖动屏幕上的手柄。 |

## 兼容性

采用 WPE WebKit 2.54.2、QNX Screen、JavaScriptCore JIT 和 ARM32 WebAssembly。支持多标签页、书签、历史、隐身模式及下载。退出隐身模式后，保存到共享存储的下载文件仍然存在。

当前版本未启用视频、Web Audio、媒体流和 WebGL。资源占用较高的网页和部分登录流程可能无法正常使用，建议用测试数据体验。基于旧版 .206 引擎的快速打包流程缺少 Classic 指针接口，测试触摸板请使用完整源码构建。

## 开发与反馈

- [架构说明](docs/ARCHITECTURE.md)介绍输入事件、网页引擎和画面显示的衔接。
- [测试方法](docs/TESTING.md)包含宿主测试、WebAssembly 样例、打包校验和真机测试。[参与开发](CONTRIBUTING.md)列出本机检查命令。
- [安全反馈](SECURITY.md)说明报告中应排除哪些敏感数据。[文件清单](FILES.txt)列出源码仓库的内容。

## 许可证

Rongl 拥有版权的原创代码和文档按 [MIT 许可证](LICENSE) 授权。分发安装包之前，请阅读[第三方声明](THIRD_PARTY_NOTICES.md)和[重新链接说明](docs/RELINKING.md)。本项目由独立开发者维护，与 BlackBerry 官方无隶属关系。
