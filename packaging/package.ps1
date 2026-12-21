param(
    [string] $Build = 'build/cmake-release',
    [string] $Iscc = 'iscc.exe'
)
$ErrorActionPreference = 'Stop'
$buildDir = (Resolve-Path -LiteralPath $Build).Path
$version = (Get-Content -LiteralPath "$buildDir/app-version.txt" -Raw).Trim()
if ($version -notmatch '^\d{1,5}\.\d{1,5}\.\d{1,5}$') { throw 'Invalid project version' }

# Reinstall into an empty prefix. An in-place CMake install can retain old Qt plugins.
$out = Join-Path $buildDir "package-$([guid]::NewGuid().ToString('N'))"
$bundle = Join-Path $out 'bundle'
$zip = Join-Path $out "AutoClicker-v$version-windows-x64.zip"
$installer = Join-Path $out "AutoClicker-v$version-Setup.exe"
cmake --install $buildDir --prefix $bundle --config Release
if ($LASTEXITCODE) { throw 'CMake deployment failed' }

$files = Get-ChildItem -LiteralPath $bundle -File -Recurse
$unpacked = ($files | Measure-Object Length -Sum).Sum
Push-Location -LiteralPath $bundle
try {
    7z a -tzip -mm=Deflate -mx=9 -mfb=258 -mpass=15 -mmt=on $zip '.\*'
    if ($LASTEXITCODE) { throw 'ZIP compression failed' }
} finally {
    Pop-Location
}

$bytes = (Get-Item -LiteralPath $zip).Length
$remaining = 20000000 - $bytes
$summary = @(
    "### AutoClicker $version (Windows x64)"
    "ZIP $bytes bytes, extracted $unpacked bytes, remaining budget $remaining bytes."
    ''
    'Largest packaged files | Bytes'
    '--- | ---:'
    $files | Sort-Object Length -Descending | Select-Object -First 10 | ForEach-Object {
        "$($_.Name) | $($_.Length)"
    }
    ''
)
$summary | Write-Output
if ($env:GITHUB_STEP_SUMMARY) { $summary | Add-Content $env:GITHUB_STEP_SUMMARY }
if ($remaining -le 0) { throw 'Portable ZIP must be strictly below 20,000,000 bytes' }

7z t $zip
if ($LASTEXITCODE) { throw 'ZIP integrity check failed' }
$check = Join-Path $out 'extracted'
Expand-Archive -LiteralPath $zip -DestinationPath $check
foreach ($file in $files) {
    $copy = Join-Path $check $file.FullName.Substring($bundle.Length + 1)
    if ((Get-FileHash -LiteralPath $copy).Hash -ne (Get-FileHash -LiteralPath $file.FullName).Hash) {
        throw "ZIP extraction mismatch for $copy"
    }
}

$runtime = Get-Item "$env:VCToolsRedistDir\x64\Microsoft.VC*.CRT\vcruntime140.dll"
if (@($runtime).Count -ne 1) { throw 'Expected one x64 VC runtime in the MSVC developer environment' }
$info = $runtime.VersionInfo
$runtimeVersion = "$($info.FileMajorPart).$($info.FileMinorPart).$($info.FileBuildPart).$($info.FilePrivatePart)"
if ($runtimeVersion -notmatch '^\d+\.\d+\.\d+\.\d+$') { throw 'Invalid VC runtime version' }
& $Iscc /Q "/DBundle=$bundle" "/DAppVersion=$version" "/DRuntimeVersion=$runtimeVersion" "/O$out" "$PSScriptRoot/AutoClicker.iss"
if ($LASTEXITCODE) { throw 'Inno Setup compilation failed' }
$size = "Installer $((Get-Item -LiteralPath $installer).Length) bytes."
Write-Output $size
Write-Output "Packages in $out"
if ($env:GITHUB_STEP_SUMMARY) { $size | Add-Content $env:GITHUB_STEP_SUMMARY }
if ($env:GITHUB_ENV) { "PACKAGE_DIR=$out" | Add-Content $env:GITHUB_ENV }
