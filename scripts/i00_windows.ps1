# SIMDIS integration gate I-00 (TULPAR-29, TULPAR-127): build SIMDIS SDK 1.25 on Windows and
# open an empty 3D scene. The SDK, its build and the run output stay outside the repository.
#
#   -Setup   clone the SDK at the pinned commit, fetch and verify the release archives,
#            configure, build and install the SDK (Release, x64) under -SdkRoot
#   -Build   build the program against the installed SDK
#   (none)   run the program and write the run record to -OutputDir
#
# -Program selects module/examples/simdis-i00 (empty scene, the default) or simdis-i01 (the replay
# viewer, which shows the dataset of -Dataset until its window is closed).
#
# Requires Visual Studio 2026 with the C++ workload and its bundled CMake and Ninja, and git.
param(
    [Parameter(Mandatory=$true)][string]$OutputDir,
    [ValidateSet('simdis-i00', 'simdis-i01')][string]$Program = 'simdis-i00',
    [string]$RunId = ($Program.Substring(7).ToUpperInvariant() + '-' + (Get-Date -Format 'yyyyMMdd-HHmmss')),
    [string]$Dataset,
    [string]$SdkRoot = "$env:USERPROFILE\Desktop\SimdisSDK",
    [string]$VisualStudio = "$env:ProgramFiles\Microsoft Visual Studio\18\Community",
    [switch]$Setup,
    [switch]$Build
)
$ErrorActionPreference = 'Stop'

$SdkCommit = '93ea92855556c101f5fe121a6f6219025612ac59'   # simdissdk-1.25
$Release = 'https://github.com/USNavalResearchLaboratory/simdissdk/releases/download/simdissdk-1.25'
$Archives = @{
    'SIMDIS_SDK_3rd_win64_vc-14.5.zip' = '0d3e0de2b5af190c22f33cc194d085d59680a41e99eb03bf39dc097dd8c7fb55'
    'SIMDIS_SDK-Data.zip'              = 'e8ca6aecc2eaa0cfa6f84da60017881912aaad661e94495a8156e839a4c5b572'
}
$tools = Join-Path $VisualStudio 'Common7\IDE\CommonExtensions\Microsoft\CMake'
$cmake = Join-Path $tools 'CMake\bin\cmake.exe'
$third = Join-Path $SdkRoot 'sdk\3rd\win64_vc-14.5'
$earth = Join-Path $third 'osgEarth\OSG-3.6.5'
$source = Join-Path (Split-Path $PSScriptRoot) "module\examples\$Program"
$stage = Join-Path $env:TEMP ('TULPAR-' + $Program.Substring(7).ToUpperInvariant())
$buildDir = Join-Path $stage 'build'
$main, $name, $arguments = if ($Program -eq 'simdis-i00') { 'main.cpp', 'simdis_empty_viewer.exe', @() }
    else { 'viewer.cpp', 'tulpar_viewer.exe', @("`"$Dataset`"") }

function Invoke-VsBatch($Name, $Lines) {
    $batch = Join-Path $stage $Name
    (@('@echo off', "call `"$VisualStudio\VC\Auxiliary\Build\vcvars64.bat`" || exit /b 1") + $Lines) |
        Set-Content -Encoding ASCII $batch
    & cmd.exe /d /c $batch
    if ($LASTEXITCODE -ne 0) { throw "$Name failed with $LASTEXITCODE" }
}

New-Item -ItemType Directory -Force $stage, $OutputDir | Out-Null

if ($Setup) {
    $sdk = Join-Path $SdkRoot 'sdk'
    if (-not (Test-Path $sdk)) {
        git clone https://github.com/USNavalResearchLaboratory/simdissdk.git $sdk
        if ($LASTEXITCODE -ne 0) { throw 'git clone failed' }
    }
    git -C $sdk checkout --detach $SdkCommit
    if ((git -C $sdk rev-parse HEAD) -ne $SdkCommit) { throw "SDK is not at $SdkCommit" }
    $downloads = Join-Path $SdkRoot 'downloads'
    New-Item -ItemType Directory -Force $downloads | Out-Null
    foreach ($name in $Archives.Keys) {
        $file = Join-Path $downloads $name
        if (-not (Test-Path $file)) { Invoke-WebRequest "$Release/$name" -OutFile $file }
        if ((Get-FileHash $file -Algorithm SHA256).Hash -ne $Archives[$name].ToUpper()) { throw "SHA-256 mismatch: $name" }
    }
    # The third-party pack unpacks to SIMDIS_SDK\3rd\win64_vc-14.5, the data pack to SIMDIS_SDK-Data.
    $unpack = Join-Path $stage 'unpack'
    if (-not (Test-Path $third)) {
        Expand-Archive (Join-Path $downloads 'SIMDIS_SDK_3rd_win64_vc-14.5.zip') $unpack -Force
        Move-Item (Join-Path $unpack 'SIMDIS_SDK\3rd') (Join-Path $sdk '3rd')
    }
    if (-not (Test-Path (Join-Path $SdkRoot 'data\SIMDIS_SDK-Data'))) {
        Expand-Archive (Join-Path $downloads 'SIMDIS_SDK-Data.zip') (Join-Path $SdkRoot 'data') -Force
    }
    & $cmake -S $sdk -B (Join-Path $SdkRoot 'build') -G 'Visual Studio 18 2026' -A x64 `
        "-DCMAKE_INSTALL_PREFIX=$SdkRoot/install" `
        '-DCMAKE_CXX_FLAGS=/DWIN32 /D_WINDOWS /W3 /GR /EHsc /D_USE_MATH_DEFINES' `
        '-DCMAKE_CXX_FLAGS_RELEASE=/MD /O2 /Ob2 /DNDEBUG' `
        '-DCMAKE_C_FLAGS=/DWIN32 /D_WINDOWS /W3' '-DCMAKE_C_FLAGS_RELEASE=/MD /O2 /Ob2 /DNDEBUG'
    if ($LASTEXITCODE -ne 0) { throw 'SDK configure failed' }
    & $cmake --build (Join-Path $SdkRoot 'build') --config Release --parallel 4
    if ($LASTEXITCODE -ne 0) { throw 'SDK build failed' }
    & $cmake --install (Join-Path $SdkRoot 'build') --config Release
    if ($LASTEXITCODE -ne 0) { throw 'SDK install failed' }
}

if ($Build) {
    Copy-Item (Join-Path $source '*') $stage -Include 'CMakeLists.txt', '*.h', '*.cc', '*.cpp'
    $prefix = "$SdkRoot\install;$third\OpenSceneGraph\3.6.5;$earth;$third\EnTT\3.16.0"
    Invoke-VsBatch 'build.cmd' @(
        "`"$cmake`" -S `"$stage`" -B `"$buildDir`" -G Ninja `"-DCMAKE_MAKE_PROGRAM=$tools\Ninja\ninja.exe`" -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_SCAN_FOR_MODULES=OFF -DCMAKE_TRY_COMPILE_CONFIGURATION=Release `"-DCMAKE_PREFIX_PATH=$prefix`" `"-DosgEarth_DIR=$earth\lib\cmake\osgearth`" || exit /b 1",
        "`"$cmake`" --build `"$buildDir`" || exit /b 1")
    exit 0
}

# Run: the third-party binaries and the installed SDK on PATH, data paths for osgEarth/GDAL/PROJ.
$env:SIMDIS_SDK_FILE_PATH = Join-Path $SdkRoot 'data\SIMDIS_SDK-Data'
$bins = @(Join-Path $SdkRoot 'install\bin') + @(Get-ChildItem $third -Recurse -Directory -Filter bin | ForEach-Object FullName)
$env:PATH = ($bins -join ';') + ';' + $env:PATH
$env:GDAL_DATA = Join-Path $SdkRoot 'install\data\GDAL'
$env:GDAL_DRIVER_PATH = Join-Path $SdkRoot 'install\bin\gdalplugins'
$env:PROJ_DATA = Join-Path $env:SIMDIS_SDK_FILE_PATH 'proj'
$env:PROJ_LIB = $env:PROJ_DATA
$exe = Join-Path $buildDir $name
if (-not (Test-Path $exe)) { throw "Build first: $exe" }
$stdout = Join-Path $OutputDir "$RunId.stdout.txt"
$stderr = Join-Path $OutputDir "$RunId.stderr.txt"
$options = @{ FilePath = $exe; WorkingDirectory = $stage; PassThru = $true; Wait = $true
    RedirectStandardOutput = $stdout; RedirectStandardError = $stderr }
if ($arguments) {
    if (-not $Dataset -or -not (Test-Path (Join-Path $Dataset 'manifest.json'))) { throw 'Give -Dataset, a directory with a manifest.json' }
    $options.ArgumentList = $arguments
}
$process = Start-Process @options
$record = [ordered]@{
    program = $Program
    runId = $RunId
    sdkVersion = 'SIMDIS SDK 1.25'
    sdkCommit = (git -C (Join-Path $SdkRoot 'sdk') rev-parse HEAD)
    exitCode = $process.ExitCode
    stdout = (Get-Content -Raw $stdout).Trim()
    stderrBytes = (Get-Item $stderr).Length
    programSha256 = (Get-FileHash $exe -Algorithm SHA256).Hash
    sourceSha256 = (Get-FileHash (Join-Path $source $main) -Algorithm SHA256).Hash
}
$record | ConvertTo-Json | Set-Content -Encoding ASCII (Join-Path $OutputDir "$RunId.json")
$record | ConvertTo-Json
if ($record.sdkCommit -ne $SdkCommit) { throw "SDK is not at $SdkCommit" }
if ($process.ExitCode -ne 0) { throw "$Program failed with exit code $($process.ExitCode)" }
Write-Host "PASS $Program $RunId"
