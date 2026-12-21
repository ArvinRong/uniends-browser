# 安装开发版 BAR

[English](INSTALL.md) · [返回首页](../README.zh-CN.md)

本教程适用于 BlackBerry Q10 和 Classic（Q20），目标系统为 BB10 10.3.3。本仓库仅提供源码和构建材料，可按 [Agent 操作指南](../AGENTS.md) 在本机生成**未签名 BAR**。项目不提供签名版或代签服务。手机需要开启开发模式，并且允许安装这类开发包。遇到签名错误时，请核对设备的部署要求，重复安装不会给文件加上签名。

SHA-256 用于核对文件是否一致，不能证明发布者身份。下载的 BAR 请使用随包提供的校验值，并将下方 `-Bar` 参数改为实际文件路径。自行构建时，使用构建脚本输出的校验值。

1. **保存网页内容。** 应用 ID 为 `com.rongl.bb10.modernfccwpe`，与此前的 WPE FCC Lab 相同。更新可能覆盖并重启旧应用。如果还需要原来的书签和历史，请不要先卸载。
2. 打开手机的「设置 → 安全和隐私 → 开发模式」，启用后查看设备 IP。通过 Wi‑Fi 安装时，在「设置 → 关于 → 网络」查看手机的 Wi‑Fi IPv4，避免误用 USB 开发地址。连接到与电脑相同的可信局域网并保持解锁。也可以使用 USB 连接。
3. 在仓库根目录打开已加载 BB10 SDK 环境的 PowerShell 7，确认能调用 `blackberry-deploy.bat` 和 Java。准备好可信构建记录中与安装包匹配的 SHA-256。指定参考包的校验值见[更新记录](../CHANGELOG.md)。
4. 运行下面的命令。若只检查文件和工具，可在最后加 `-WhatIf`，不会连接手机。

```powershell
$address = Read-Host '手机 IP'
$expected = Read-Host '预期 SHA-256'
./scripts/install-device.ps1 -Device $address -Sha256 $expected -Bar ./out/Uniends-Browser-0.14.22.216.bar
```

5. 在本机输入开发模式密码，核对确认框里的机型和 IP，再允许安装。脚本调用 SDK 的 BarDeploy.jar，不保存密码。SDK 需要通过进程参数接收密码，本机其他有权限的进程可能看到，请在可信电脑上执行。
6. 出现 `result::success` 表示安装成功，数字结果是启动进程号。若手机仍停在桌面，请手动点开 **Uniends Browser**。共享文件权限用于下载。先访问 `https://example.com`，展开底栏，再按[测试文档](TESTING.md)检查交互。

连接超时先检查手机是否解锁、IP 是否变化。密码错误请先核实，避免反复尝试。卸载时使用系统桌面的卸载功能，应用本地数据可能被清除，共享下载目录里的文件可能保留。
