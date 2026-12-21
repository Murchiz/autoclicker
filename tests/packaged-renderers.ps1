param(
    [Parameter(Mandatory)] [string] $PackageDir,
    [string] $Qt = $env:Qt6_DIR,
    [string[]] $Renderers = @('software', 'd3d11', 'd3d12', 'vulkan')
)
$ErrorActionPreference = 'Stop'
# Add only the input-isolated test launcher and Qt Test to the extracted copy.
$bin = (Resolve-Path "$PackageDir/extracted/bin").Path
Copy-Item "$PackageDir/../tests/controller_tests.exe" $bin
Copy-Item "$Qt/bin/Qt6Test.dll" $bin
$original = @{}
foreach ($name in 'PATH','QT_PLUGIN_PATH','QML_IMPORT_PATH','QML2_IMPORT_PATH','QT_QUICK_BACKEND','QSG_RHI_BACKEND','TEST_PACKAGED_RENDERER') {
    $original[$name] = [Environment]::GetEnvironmentVariable($name)
    [Environment]::SetEnvironmentVariable($name, $null)
}
try {
    $env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
    $failures = @()
    foreach ($renderer in $Renderers) {
        $env:TEST_PACKAGED_RENDERER = $renderer
        $env:QT_QUICK_BACKEND = if ($renderer -eq 'software') { 'software' }
        $env:QSG_RHI_BACKEND = if ($renderer -ne 'software') { $renderer }
        $log = "renderer-$renderer.txt"
        $process = Start-Process -FilePath "$bin/controller_tests.exe" -WorkingDirectory $bin -WindowStyle Hidden -PassThru -Wait -ArgumentList "profileUi -o $log,txt"
        if (Test-Path "$bin/$log") { Get-Content "$bin/$log" }
        Write-Output "$renderer exited with $($process.ExitCode)"
        if ($process.ExitCode -ne 0) { $failures += $renderer }
    }
    if ($failures) { throw "Renderer checks failed for $failures" }
} finally {
    foreach ($name in $original.Keys) { [Environment]::SetEnvironmentVariable($name, $original[$name]) }
}
