param(
    [string]$Version = "0.0.1",
    [string]$BuildDir = "",
    [string]$OutDir = "",
    [int]$Jobs = 4
)

$ErrorActionPreference = "Stop"

$RootDir = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$CleanVersion = $Version.TrimStart("v")
if ([string]::IsNullOrWhiteSpace($BuildDir)) {
    $BuildDir = Join-Path $RootDir "cmake-build-release"
}
if ([string]::IsNullOrWhiteSpace($OutDir)) {
    $OutDir = Join-Path $RootDir "out\installers"
}

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$NsisDir = "C:\Program Files (x86)\NSIS"
if ((Test-Path $NsisDir) -and ($env:PATH -notlike "*$NsisDir*")) {
    $env:PATH = "$NsisDir;$env:PATH"
}

cmake -S $RootDir -B $BuildDir -G Ninja `
    -DCMAKE_BUILD_TYPE=Release `
    -DSYNAPSE_BUILD_TESTS=OFF `
    -DSYNAPSE_PACKAGE_VERSION="$CleanVersion"

if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

cmake --build $BuildDir --parallel $Jobs
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

cpack --config (Join-Path $BuildDir "CPackConfig.cmake") -B $OutDir -G "NSIS;ZIP"
if ($LASTEXITCODE -ne 0) {
    $NsisLog = Join-Path $OutDir "_CPack_Packages\win64\NSIS\NSISOutput.log"
    if (Test-Path $NsisLog) {
        Write-Host "--- NSISOutput.log ---"
        Get-Content $NsisLog
    }
    exit $LASTEXITCODE
}

$NsisExe = Join-Path $OutDir "SynapseCode-$CleanVersion-win64.exe"
$SetupExe = Join-Path $OutDir "SynapseCode-$CleanVersion-win64-setup.exe"
if (Test-Path $NsisExe) {
    Move-Item -Force $NsisExe $SetupExe
}

$PortableZip = Join-Path $OutDir "SynapseCode-$CleanVersion-win64.zip"
$RenamedZip = Join-Path $OutDir "SynapseCode-$CleanVersion-win64-portable.zip"
if (Test-Path $PortableZip) {
    Move-Item -Force $PortableZip $RenamedZip
}

Remove-Item -Recurse -Force -ErrorAction SilentlyContinue (Join-Path $OutDir "_CPack_Packages")

Write-Host "Generated Windows installers in ${OutDir}:"
Get-ChildItem $OutDir | Format-Table Name, Length
