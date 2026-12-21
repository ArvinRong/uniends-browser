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

## 开始使用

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
