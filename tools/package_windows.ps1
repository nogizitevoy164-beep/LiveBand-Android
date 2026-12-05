param(
    [string]$BuildDir = "out/build/windows-release/LiveBand_artefacts/Release",
    [string]$OutputDir = "dist/LiveBand"
)

$ErrorActionPreference = "Stop"
$repo = (Resolve-Path (Join-Path $PSScriptRoot ".."))
$build = Join-Path $repo $BuildDir
$output = Join-Path $repo $OutputDir
$exe = Join-Path $build "LiveBand.exe"

if (-not (Test-Path -LiteralPath $exe -PathType Leaf)) {
    throw "LiveBand.exe was not found at $exe. Build with: cmake --preset windows-release; cmake --build --preset windows-release"
}

New-Item -ItemType Directory -Force -Path $output | Out-Null
Copy-Item -LiteralPath $exe -Destination (Join-Path $output "LiveBand.exe") -Force
Copy-Item -LiteralPath (Join-Path $repo "assets") -Destination $output -Recurse -Force
foreach ($file in @("LICENSE", "README.md", "THIRD_PARTY.md")) {
    Copy-Item -LiteralPath (Join-Path $repo $file) -Destination (Join-Path $output $file) -Force
}

$zip = Join-Path $repo "dist/LiveBand-windows-portable.zip"
if (Test-Path -LiteralPath $zip) { Remove-Item -LiteralPath $zip -Force }
Compress-Archive -Path (Join-Path $output "*") -DestinationPath $zip -Force
Write-Output "Portable package: $output"
Write-Output "ZIP package: $zip"
