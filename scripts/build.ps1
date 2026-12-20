[CmdletBinding()]
param([switch]$RebuiltEngine)
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent
$src = 'src'
$out = Join-Path $repo 'out'
$deps = Join-Path $out 'host-deps'
$build = 'out/host'
$stage = Join-Path $out 'stage'
Push-Location -LiteralPath $repo
try {
    foreach ($path in $build,$stage) { New-Item -ItemType Directory -Path $path -Force | Out-Null }
    foreach ($name in 'QNX_HOST','QNX_TARGET','JAVA_HOME') {
        if (!(Test-Path -LiteralPath "Env:$name")) { throw "Set $name before building" }
    }
    $bin = Join-Path $env:QNX_HOST 'usr/bin'
    $env:PATH = "$bin;$env:JAVA_HOME/bin;$env:PATH"
    function Invoke-BrowserTool([string]$Tool, [string[]]$Arguments) {
        & "$bin/$Tool" @Arguments
        if ($LASTEXITCODE -ne 0) { throw "$Tool failed ($LASTEXITCODE)" }
    }
    $archives = @{
        'sqlite3.h' = 'e4c7cbe26831b3d5f5d175a31efe50a919c2f38ce87ec85094d2ff1e729c29c8'
        'libsqlite3-qnx.a' = '980959df28ee3747cc8008d6d41e84b6902df32ad3ccc8544dba054907463c3e'
        'libbb10-aeabi.a' = '257711ba1cc5d703978c2ade15ece5ed7bc102bf6f0475b63c44209ca60f99be'
    }
    foreach ($name in $archives.Keys) {
        if ((Get-FileHash -LiteralPath "$deps/$name").Hash -ne $archives[$name]) { throw "Unexpected $name" }
    }
    [xml]$descriptor = Get-Content -Raw -LiteralPath "$repo/packaging/bar-descriptor.xml"
    $version = "$($descriptor.qnx.versionNumber).$($descriptor.qnx.buildId)"
    $bar = Join-Path $out "Uniends-Browser-$version.bar"
    foreach ($line in Get-Content -LiteralPath "$repo/packaging/runtime.sha256") {
        $hash, $entry = $line -split '  ', 2
        $name = Split-Path $entry -Leaf
        $file = "$out/runtime/$name"
        $support = $name -in 'libp11-kit.so.0','p11-kit-trust-qnx.so','test-ca.pem'
        if (($support -or !$RebuiltEngine) -and (Get-FileHash -LiteralPath $file).Hash -ne $hash) {
            throw "Unexpected runtime $name. See docs/BUILD.md."
        }
        Copy-Item -LiteralPath $file -Destination $stage -Force
    }
    Copy-Item -LiteralPath "$repo/packaging/bar-descriptor.xml","$repo/packaging/uniends-browser.png" -Destination $stage -Force
    $qt = "$env:QNX_TARGET/usr/include/qt4"
    $includes = @("-I$qt","-I$qt/QtCore","-I$qt/QtGui","-I$build")
    $ui = "$src/browser-shell"
    Invoke-BrowserTool 'moc.exe' ($includes + @("$src/modern-cascades-host.cpp",'-o',"$build/modern-cascades-host.moc"))
    $cpp = @("$src/modern-cascades-host.cpp")
    foreach ($unit in 'browser-shell','browser-script-dialog','browser-option-menu','browser-downloads',
        'browser-i18n','browser-library-panel','browser-library-controller') {
        $moc = "$build/moc_$($unit -replace '-','_').cpp"
        Invoke-BrowserTool 'moc.exe' ($includes + @("$ui/$unit.h",'-o',$moc))
        $cpp += @("$ui/$unit.cpp",$moc)
    }
    $objects = @()
    $cCompiler = '-V4.8.3,gcc_ntoarmv7le'
    foreach ($unit in 'browser-shell/browser-store','browser-shell/browser-library','browser-shell/browser-library-panel-model',
        'bb10-address-input','bb10-tab-list') {
        $object = "$build/$(Split-Path $unit -Leaf).o"
        Invoke-BrowserTool 'qcc.exe' @($cCompiler,'-O2','-Wc,-Wall,-Wextra,-Werror,-std=gnu99','-fPIC',"-I$deps",'-c',"$src/$unit.c",'-o',$object)
        $objects += $object
    }
    Invoke-BrowserTool 'lrelease.exe' @("$ui/translations/bb10browser_zh_CN.ts",'-qm',"$stage/bb10browser_zh_CN.qm")
    $hostFile = "$stage/modern-cascades-host.so"
    $arm = "$env:QNX_TARGET/armle-v7"
    # The Cascades library list needs RTTI even when the host itself loads successfully.
    $flags = @('-V4.8.3,gcc_ntoarmv7le_cpp-ne','-lang-c++','-O2','-Wc,-std=gnu++11','-fPIC','-shared','-frtti',
        '-fno-exceptions',"-L$arm/usr/lib/qt4/lib","-L$arm/lib/gcc/4.6.3",'-Wl,-z,defs','-Wl,--allow-shlib-undefined')
    $libs = @("$deps/libsqlite3-qnx.a","$deps/libbb10-aeabi.a",'-lbbcascades','-lbbsystem','-lbb','-lQtCore',
        '-lQtGui','-lbps','-lscreen','-lclipboard','-lm','-o',$hostFile)
    Invoke-BrowserTool 'qcc.exe' ($flags + $includes + $cpp + $objects + $libs)
    $symbols = & "$bin/ntoarm-nm.exe" -C --defined-only $hostFile
    if ($LASTEXITCODE -ne 0 -or !($symbols -match '\btypeinfo for LibraryItems::Item$')) { throw 'Missing list item RTTI' }
    Invoke-BrowserTool 'qcc.exe' @($cCompiler,'-lang-c','-Wc,-std=c99','-D_QNX_SOURCE','-DBB10_INTERACTIVE_PREVIEW=1',
        '-DBB10_INTERACTIVE_BROWSER_SHELL=1','-DBB10_INTERACTIVE_SYSTEM_IME=1','-Wall','-Wextra','-Werror',
        "$src/bootstrap.c",'-o',"$stage/bootstrap")
    Set-Location -LiteralPath $stage
    Invoke-BrowserTool 'blackberry-nativepackager.bat' @('-package',$bar,'bar-descriptor.xml')
} finally {
    Pop-Location
}
Get-FileHash -LiteralPath $bar | Format-List Path,Hash
