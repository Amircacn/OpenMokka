param(
  [string]$BuildDir = "$PSScriptRoot\..\build-vtk",
  [string]$MsysBin = "C:\msys64\ucrt64\bin",
  [string]$OutDir = "$PSScriptRoot\..\dist",
  [string]$Version = "0.8.0"
)

$ErrorActionPreference = "Stop"
$exePath = Join-Path (Resolve-Path $BuildDir) "bin\Mokka.exe"
if (!(Test-Path $exePath)) {
  throw "Mokka.exe not found at $exePath. Build Mokka first."
}

$stageName = "OpenMokka-$Version-win64-portable"
$stageDir = Join-Path $OutDir $stageName
if (Test-Path $stageDir) {
  Remove-Item $stageDir -Recurse -Force
}
New-Item -ItemType Directory -Path $stageDir -Force | Out-Null

Write-Host "==> Copying Mokka.exe to $stageDir"
Copy-Item $exePath -Destination (Join-Path $stageDir "Mokka.exe") -Force

$helpSrc = Join-Path $BuildDir "Documentation\MokkaHelp"
if (Test-Path $helpSrc) {
  Copy-Item $helpSrc -Destination (Join-Path $stageDir "MokkaHelp") -Recurse -Force
}
$helpAlt = Join-Path $BuildDir "bin\MokkaHelp"
if ((Test-Path $helpAlt) -and !(Test-Path (Join-Path $stageDir "MokkaHelp"))) {
  Copy-Item $helpAlt -Destination (Join-Path $stageDir "MokkaHelp") -Recurse -Force
}
$manualPdf = Join-Path $PSScriptRoot "..\docs\OpenMokka_User_Manual.pdf"
if (Test-Path $manualPdf) {
  $helpDst = Join-Path $stageDir "MokkaHelp"
  if (!(Test-Path $helpDst)) { New-Item -ItemType Directory -Path $helpDst -Force | Out-Null }
  Copy-Item $manualPdf -Destination (Join-Path $helpDst "OpenMokka_User_Manual.pdf") -Force
}

$env:PATH = "$MsysBin;" + $env:PATH
$windeployqt = Join-Path $MsysBin "windeployqt6.exe"
if (Test-Path $windeployqt) {
  Write-Host "==> Running windeployqt6..."
  & $windeployqt --release --no-translations --no-opengl-sw --no-system-d3d-compiler --dir $stageDir (Join-Path $stageDir "Mokka.exe")
}

Write-Host "==> Collecting transitive UCRT64 runtime DLLs via objdump..."
$objdump = Join-Path $MsysBin "objdump.exe"
$copied = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
$queue = [System.Collections.Generic.Queue[string]]::new()

# Seed BFS with Mokka.exe and all deployed Qt plugin DLLs / root DLLs
Get-ChildItem -Path $stageDir -Recurse -Include *.exe, *.dll | ForEach-Object {
  $queue.Enqueue($_.FullName)
  [void]$copied.Add($_.Name)
}

while ($queue.Count -gt 0) {
  $bin = $queue.Dequeue()
  $lines = & $objdump -p $bin 2>$null | Select-String "DLL Name:\s+(\S+)"
  foreach ($m in $lines) {
    $dllName = $m.Matches[0].Groups[1].Value
    if ($copied.Contains($dllName)) { continue }
    $srcDll = Join-Path $MsysBin $dllName
    if (Test-Path $srcDll) {
      $dstDll = Join-Path $stageDir $dllName
      Copy-Item $srcDll -Destination $dstDll -Force
      [void]$copied.Add($dllName)
      $queue.Enqueue($dstDll)
    }
  }
}

$readmeSrc = Join-Path $PSScriptRoot "..\README.md"
if (Test-Path $readmeSrc) {
  Copy-Item $readmeSrc -Destination (Join-Path $stageDir "README.md") -Force
}

# Create portable marker so users know this folder works standalone
Set-Content -Path (Join-Path $stageDir "portable.txt") -Value "MokkaPro Portable Edition ($Version)`r`nRun Mokka.exe directly."

$zipPath = Join-Path $OutDir "$stageName.zip"
if (Test-Path $zipPath) { Remove-Item $zipPath -Force }
Write-Host "==> Compressing Portable ZIP -> $zipPath"
Compress-Archive -Path $stageDir -DestinationPath $zipPath -CompressionLevel Optimal

Write-Host "==> Portable build complete: $zipPath"
