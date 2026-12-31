# Запуск из Developer PowerShell x64 с Qt 6.8.3 MSVC в PATH.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$BuildDir)

$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$build = (Resolve-Path -LiteralPath $BuildDir).Path
$package = Join-Path $build "deploy-$([guid]::NewGuid())"
$zip = Join-Path $build 'phone_contacts-windows-x64.zip'
New-Item -ItemType Directory -Path $package | Out-Null
Copy-Item -LiteralPath (Join-Path $build 'phone_contacts.exe') -Destination $package
$binary = Join-Path $package 'phone_contacts.exe'

# Развёртываем зависимости в новом каталоге, чтобы исключить старые DLL и рабочую БД.
windeployqt --release --no-compiler-runtime --include-plugins qoffscreen --qmldir (Join-Path $root 'qml') $binary
if ($LASTEXITCODE) { throw "windeployqt failed ($LASTEXITCODE)" }
$crt = Get-ChildItem -Path "$env:VCToolsRedistDir\x64\Microsoft.VC*.CRT\*.dll" -File
if (!$crt) { throw 'MSVC x64 redistributable DLLs not found' }
$crt | Copy-Item -Destination $package
Set-Content -LiteralPath (Join-Path $package 'qt.conf') -Encoding ascii -Value @(
    '[Paths]', 'Prefix=.', 'Plugins=.', 'QmlImports=qml'
)

foreach ($file in 'Qt6Core.dll', 'msvcp140.dll', 'platforms/qwindows.dll',
         'platforms/qoffscreen.dll', 'sqldrivers/qsqlite.dll', 'qml/QtQuick/Controls/qmldir') {
    if (!(Test-Path -LiteralPath (Join-Path $package $file))) { throw "Missing $file" }
}

Compress-Archive -Path "$package\*" -DestinationPath $zip -Force
$check = Join-Path $build "verify-$([guid]::NewGuid())"
Expand-Archive -LiteralPath $zip -DestinationPath $check

# Только дочерний процесс получает минимальное окружение.
$start = [System.Diagnostics.ProcessStartInfo]::new()
$start.FileName = Join-Path $check 'phone_contacts.exe'
$start.WorkingDirectory = $check
$start.Arguments = '--smoke-test'
$start.UseShellExecute = $false
$start.CreateNoWindow = $true
$start.EnvironmentVariables['PATH'] = "$env:SystemRoot\System32;$env:SystemRoot"
foreach ($key in 'QTDIR','QT_PLUGIN_PATH','QML_IMPORT_PATH','QML2_IMPORT_PATH',
         'QT_QPA_PLATFORM_PLUGIN_PATH','QT_QUICK_CONTROLS_STYLE') {
    $start.EnvironmentVariables.Remove($key)
}
$start.EnvironmentVariables['QT_QPA_PLATFORM'] = 'offscreen'
$start.EnvironmentVariables['QT_QUICK_BACKEND'] = 'software'
$process = [System.Diagnostics.Process]::Start($start)
try {
    if (!$process.WaitForExit(30000)) {
        $process.Kill()
        throw 'Package smoke test timed out'
    }
    if ($process.ExitCode) { throw "Package smoke test failed ($($process.ExitCode))" }
} finally {
    $process.Dispose()
}
Get-FileHash -LiteralPath $zip -Algorithm SHA256
