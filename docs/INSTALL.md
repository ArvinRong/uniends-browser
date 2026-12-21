# Install a development BAR

[简体中文](INSTALL.zh-CN.md) · [Project home](../README.md)

Use a Q10 or Classic running BB10 10.3.3 that accepts the build's signing and deployment setup. This development BAR has no public release signature. Enabling development mode alone may not be enough. A failed signature check requires a compatible signed package or authorized development setup.

1. Save open pages. The ID `com.rongl.bb10.modernfccwpe` is shared with earlier WPE FCC Lab builds. Updating may replace that application and restart it. Do not uninstall to fix an upgrade error if you need its local data.
2. Open **Settings → Security and Privacy → Development Mode** on the phone, enable it and note the device IP. Connect by USB or a trusted local Wi-Fi network. Unlock the phone.
3. Start PowerShell 7 in the source checkout with the BB10 SDK environment loaded. Confirm `blackberry-deploy.bat` and Java are available. Use the SHA-256 value from the trusted build record for your exact file. See [Changes](../CHANGELOG.md) for the specific reference build.
4. Run the following. Use `-WhatIf` to verify the file and tools without contacting the device.

```powershell
$address = Read-Host 'Device IP'
$expected = Read-Host 'Expected SHA-256'
./scripts/install-device.ps1 -Device $address -Sha256 $expected -Bar ./out/Uniends-Browser-0.14.22.216.bar
```

5. Enter the password locally and verify the model and IP in the confirmation prompt. The script invokes the SDK's BarDeploy.jar and does not save the password. The SDK takes a command-line argument that may be visible to local process inspection. Use a trusted computer.
6. Look for `result::success`. A numeric result is a launch process ID. If the phone stays on the desktop, tap **Uniends Browser**. Shared-file permission is used for downloads. Open `https://example.com`, expand the bottom strip, then try the [device tests](TESTING.md).

If a connection times out, check the current IP and unlock state. If the password is rejected, stop and verify it before retrying. To remove the app, use the normal home-screen uninstall action. App-local data may be removed. Files already saved to shared downloads can remain.
