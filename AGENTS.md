# Uniends Browser · Agent build and Wi-Fi installation guide

用户说「帮我编译生成 BAR」时，完成第 1–3 步并交付经过验证的文件。只有用户明确要求安装，才执行第 4 步。用用户的语言沟通，开发模式密码只在用户电脑的交互窗口输入。

For “build me a BAR”, run steps 1–3. For “install it on my phone over Wi-Fi”, run step 4 with the user's current phone IP and a verified build. For an install-only request, reuse the build and its recorded digest if available. No Git metadata, prior BAR, USB, SSH key, root shell or signing service is needed for the source build.

Work from the folder containing `FILES.txt` and `packaging/bar-descriptor.xml`. A GitHub **Download ZIP** extracted with its directory structure is fine. Record the Git revision if available. Otherwise identify the source by its archive digest if available and the descriptor version. Keep user edits. Do not commit, push, upload packages, uninstall apps or change the phone's security settings as part of a build.

## 1. Check the host first

Default to **Windows with PowerShell 7, Python 3.9+ and WSL2 Ubuntu 24.04 x86-64**, the verified setup. The cross-toolchain, dependencies and WPE engine build under Linux. The Cascades shell, BAR and installer use Windows SDK tools. For installation alone with an existing verified BAR, skip Linux checks and builds.

If the user chooses an [untested alternative](docs/BUILD.md#build-environments), use Ubuntu 24.04 x86-64 in a VM or on a separate trusted machine alongside Windows. Skip WSL checks for either option. Use the same source ZIP or clean revision on both sides. Use private SDK mounts supplied by the user. Do not send the SDK or device credentials to a remote builder. If WSL is unavailable, present the alternatives with their verification status before switching environments.

Use a short, simple source path such as `D:\src\uniends-browser`. If the user's path contains spaces, parentheses or non-ASCII characters, use a new local working copy in a simple path. Copy only the entries in `FILES.txt`, keeping relative paths and bytes. Never move or clean the original. Use a fresh build folder if `out/` already contains an unrelated build.

Find the installed **BlackBerry 10 Native SDK** target 10.3.1.995 and host 10.3.1.12 under the user's SDK installation. Respect [SDK and third-party terms](docs/DISTRIBUTION.md). The user supplies the SDK. Use its initialized environment, or set these variables in the current PowerShell session from the actual locations. Use these directories to identify a matching SDK.

| Variable | Directory to locate |
| --- | --- |
| `QNX_HOST` | `host_10_3_1_12\win32\x86`, containing `usr\bin\qcc.exe` |
| `QNX_TARGET` | `target_10_3_1_995\qnx6`, containing `usr\include\qt4` and `armle-v7` |
| `QNX_CONFIGURATION` | SDK configuration, commonly `Join-Path $env:LOCALAPPDATA 'Research In Motion\BlackBerry Native SDK'` |
| `JAVA_HOME` | Compatible Java runtime root with `bin\java.exe`. Check the Momentics bundled JRE first. |

Check the environment and project in PowerShell. If the Python launcher is missing, substitute an explicit Python 3 executable throughout. The SDK can put Python 2 first on PATH.

```powershell
$ErrorActionPreference = 'Stop'
if ($PSVersionTable.PSVersion.Major -lt 7) { throw 'Run in pwsh 7+' }
foreach ($key in 'QNX_HOST','QNX_TARGET','QNX_CONFIGURATION','JAVA_HOME') {
    $value = [Environment]::GetEnvironmentVariable($key)
    if (!$value -or !(Test-Path -LiteralPath $value -PathType Container)) {
        throw "Missing SDK environment path for $key"
    }
}
$bin = Join-Path $env:QNX_HOST 'usr/bin'
$env:PATH = "$bin;$env:JAVA_HOME/bin;$env:PATH"
foreach ($name in 'qcc.exe','moc.exe','lrelease.exe','ntoarm-nm.exe','blackberry-nativepackager.bat') {
    if (!(Test-Path -LiteralPath (Join-Path $bin $name))) { throw "Missing SDK tool $name" }
}
Get-Command java.exe,py.exe
py -3 tests/check-project.py
if ($LASTEXITCODE -ne 0) { throw 'Source check failed' }
```

For the default WSL2 build only, run `wsl.exe --list --verbose` in PowerShell and confirm the intended Ubuntu distribution uses version 2.

If a prerequisite is missing, identify the missing component and its expected path before asking the user. Group missing inputs into one request. Use the [Ubuntu prerequisite list](docs/DEPENDENCIES.md#host-prerequisites) for packages. If system changes require approval, explain which changes are needed. Do not use an unrelated QNX SDP, download a third-party SDK repack or accept license agreements for the user.

## 2. Build the ARM engine and prepare Windows inputs

Use **one Bash session** in Ubuntu. Replace both example SDK paths below before running the commands.

- WSL2: change to the shared checkout with a command such as `cd "$(wslpath -u 'D:\src\uniends-browser')"`. Convert the actual Windows target and host paths with `wslpath -u`.
- VM or separate host: change to the matching Linux checkout and use native Linux paths to the SDK mounts. Check access to both SDK files below before fetching inputs.

Use a dedicated Linux filesystem workspace with ample free disk and memory. The first build can take hours. Reduce JOBS if memory is tight. Keep the same Linux environment, user and absolute paths when resuming. If the agent runs commands in separate shells, save the exports outside Git and source them in each shell.

```bash
set -euo pipefail
export BB10_SDK_TARGET=/mnt/d/bbndk/target_10_3_1_995/qnx6
export BB10_SDK_HOST=/mnt/d/bbndk/host_10_3_1_12/win32/x86
cache="$HOME/uniends-inputs"
build="$HOME/uniends-build-01"
export BB10_BUILDER="$cache/builder" BB10_GNU_SOURCES="$cache/gnu"
export BB10_SOURCES="$cache/ubuntu" WPE_ARCHIVE="$cache/wpewebkit-2.54.2.tar.xz"
export BB10_CA_BUNDLE="$cache/cacert-2026-10-20.pem"
export BB10_TOOLCHAIN="$build/compiler/qnx800" BB10_DEPS="$build/deps"
export BB10_WORK="$build/wpe" JOBS=4
test -f "$BB10_SDK_TARGET/armle-v7/lib/gcc/4.8.3/libatomic.a"
test -f "$BB10_SDK_HOST/usr/lib/gcc/arm-unknown-nto-qnx8.0.0eabi/4.8.3/crtbegin.o"
test "$(uname -sm)" = 'Linux x86_64'
for tool in clang-18 ld.lld-17 cmake ninja git python3 dpkg-source curl meson; do
    command -v "$tool"
done
df -h "$HOME" .
free -h
```

Replace `uniends-build-01` with a new unused directory name for each new source tree, SDK, patch and build configuration. The parent of `qnx800` must start empty. Reuse the verified download cache across builds. [fetch-inputs.sh](scripts/fetch-inputs.sh) obtains the pinned external builder files, GNU sources, WebKit, public CA bundle and suffix list, then calls [fetch.py](deps/fetch.py) for the Ubuntu archives. It does not fetch the BlackBerry SDK. For a fully populated offline cache run only the `--offline` fetch command.

```bash
set -euo pipefail
bash scripts/fetch-inputs.sh
bash scripts/fetch-inputs.sh --offline
bash scripts/build-toolchain.sh
bash scripts/build-deps.sh
bash tests/check-sysroot.sh
bash scripts/prepare-host.sh
bash scripts/build-engine.sh configure
bash scripts/build-engine.sh build
python3 tests/check-engine.py out/runtime
(cd out/runtime && sha256sum -c ../engine.sha256 && sha256sum -c ../trust.sha256)
```

Run the stages in order. Keep long-running jobs attached to a session you can poll, or redirect each stage's output to a log outside the source folder and collect its exit code. Resume at the failed stage after correcting the first error. Check `$BB10_DEPS/logs/` for dependency failures. Never run two builds in the same prefix. See the [dependency guide](docs/DEPENDENCIES.md) for the cache layout.

- The default Ubuntu download checks the live archive and falls back on HTTP 404 to the 2026-11-01 snapshot. Explicit `--mirror` arguments replace both defaults. Use one or more trusted roots exposing `pool/` or prepopulate the cache with matching files. Report the exact missing name and expected digest if blocked.
- Hash mismatch? Preserve the suspect file, obtain a matching input in a fresh cache and verify it. Never change a pin to make a build pass. Do not edit SDK headers or reuse an old patched prefix.
- A successful configure is only the start of the engine build. After a memory-related failure, lower `JOBS` and resume the same build. For a changed patch or incompatible prefix, switch to a fresh workspace.
- The default build retains direct IMF. For a user-requested build without those interfaces, export `BB10_DIRECT_IMF=OFF` before configuring and building in a fresh workspace, then add `--no-direct-imf` to the BAR check. Explain the input limitations in [Build](docs/BUILD.md). Do not silently switch modes to work around a build error.
- The Linux checkout now contains `out/host-deps/`, `out/runtime/`, `out/engine.sha256` and `out/trust.sha256`. For separate Linux and Windows checkouts, verify identical sources and [transfer all four outputs](docs/BUILD.md#transfer-and-package-the-full-build) together into an empty Windows `out/`, including `out/runtime/upstream-notices.txt`. A shared checkout needs no transfer. Do not overwrite them with the legacy .206 quick-build assets.

## 3. Package and verify on Windows

Return to the SDK PowerShell session at the source root. The [full build](docs/BUILD.md) requires both switches. Resolve the output name from the descriptor. Do not pick the newest file in a directory of old BARs.

```powershell
$ErrorActionPreference = 'Stop'
[xml]$descriptor = Get-Content -Raw -LiteralPath ./packaging/bar-descriptor.xml
$version = "$($descriptor.qnx.versionNumber).$($descriptor.qnx.buildId)"
$bar = Join-Path $PWD.Path "out/Uniends-Browser-$version.bar"
./scripts/build.ps1 -RebuiltEngine -RebuiltDependencies
$check = py -3 tests/check-bar.py --full $bar
if ($LASTEXITCODE -ne 0 -or $check -notmatch 'SHA-256 ([0-9a-f]{64})$') {
    throw 'BAR verification failed'
}
$expected = $Matches[1]
if ((Get-FileHash -LiteralPath $bar -Algorithm SHA256).Hash -ne $expected) {
    throw 'BAR changed since verification'
}
$check
"$bar ($((Get-Item -LiteralPath $bar).Length) bytes)"
```

The [package check](tests/check-bar.py) compares the assets to the staging directory and checks the manifest, descriptor, ARM architecture, entry list and CRCs. Deliver the **absolute path** as a local link where supported, version, byte size, full SHA-256 and checks performed. Say that this is an **unsigned development BAR**. Keep the digest with the user's local build record. Report any skipped build stages. If only a build was requested, finish here. No phone or password is needed.

## 4. Optional Wi-Fi install and launch

Only deploy to a device the user has identified for installation. Use the current **phone Wi-Fi IPv4**, not its USB development address, the computer's address or a previously used IP. No network scan is needed. Ask the user to save any open work, unlock the device, enable **Settings → Security and Privacy → Development Mode**, and check **Settings → About → Network** for the Wi-Fi IP. Use the same trusted LAN with client-to-client access. Target devices are BB10 10.3.3 Q10 and Classic/Q20. The ID `com.rongl.bb10.modernfccwpe` also belongs to WPE FCC Lab. Updating it may close and replace that app. Preserve its data.

Use the SDK PowerShell 7 environment. For install-only requests, set `$bar` to the absolute path of the verified package and `$expected` to the full SHA-256 from the trusted build record. Do not derive the expected hash from an unverified file. If the user supplied the current address, assign it directly as an IP literal instead of prompting for it again. Keep `$ErrorActionPreference = 'Stop'`. An install-only shell also needs `$env:PATH = "$env:QNX_HOST/usr/bin;$env:JAVA_HOME/bin;$env:PATH"` so `blackberry-deploy.bat` and `java.exe` resolve to the matching SDK tools.

```powershell
$address = [ipaddress](Read-Host 'Current phone Wi-Fi IPv4')
if ($address.AddressFamily -ne 'InterNetwork') { throw 'Use the phone Wi-Fi IPv4' }
./scripts/install-device.ps1 -Device $address -Bar $bar -Sha256 $expected -WhatIf
```

This dry run checks the file digest, Java and the SDK deployment tool locally. It does not contact the phone. Stop on any error. For installation, choose **one** of the following methods.

**Agent with a non-interactive shell on the user's Windows desktop.** Open a visible PowerShell window for the user to enter the password and confirm the device. The new window inherits the SDK environment. Do not send credentials through the agent.

```powershell
$installer = (Resolve-Path -LiteralPath ./scripts/install-device.ps1).Path
$arguments = @('-NoProfile','-NoExit','-File',('"{0}"' -f $installer),
    '-Device',$address.ToString(),'-Bar',('"{0}"' -f $bar),'-Sha256',$expected,'-Confirm')
Start-Process -FilePath (Get-Command pwsh.exe -CommandType Application -TotalCount 1).Source -ArgumentList $arguments -WorkingDirectory $PWD.Path -WindowStyle Normal
```

**Already in a user-controlled interactive PowerShell session.** Run the installer in that session.

```powershell
./scripts/install-device.ps1 -Device $address -Bar $bar -Sha256 $expected -Confirm
```

The user types the development password locally and checks the reported model and IP before accepting. Never request it in chat, capture keystrokes, save it in a file, set a password environment variable or print the Java command line. The old SDK passes the password as a Java process argument. Use only a trusted computer. If no visible terminal is available, provide the local interactive command and build details to the user.

- A window opening or a zero shell exit code alone is inconclusive. Verify `result::success` in the installer output. A positive numeric `result::` indicates a launch PID. For a separate terminal, ask for the status lines only if you cannot see them. Report installation, launch and on-screen behavior separately.
- If there is no launch confirmation or the screen stays on the desktop, open **Uniends Browser** manually and try `https://example.com`. See [device checks](docs/TESTING.md). Do not claim a device test from a dry run.
- For timeout, check the current Wi-Fi IP, unlock state, LAN isolation and Development Mode. For an authentication failure, stop retries and let the user verify their password locally. For a signing rejection, explain that Development Mode alone does not guarantee acceptance. Do not bypass device policy or automatically uninstall the previous app. See [Install](docs/INSTALL.md) · [中文安装](docs/INSTALL.zh-CN.md).
