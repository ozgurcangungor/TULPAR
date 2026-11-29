param(
    [Parameter(Mandatory=$true)][string]$OutputDir,
    [string]$MockupDir,
    [string]$SdkRoot = "$env:USERPROFILE\Desktop\SimdisSDK",
    [string]$VisualStudio = "$env:ProgramFiles\Microsoft Visual Studio\18\Community",
    [switch]$Build
)
$ErrorActionPreference = 'Stop'
$source = Join-Path (Split-Path $PSScriptRoot) 'module\examples\simdis-i01'
$stage = Join-Path $env:TEMP 'TULPAR-I01'
$buildDir = Join-Path $stage 'build'
if ($Build) {
    New-Item -ItemType Directory -Force $stage, $OutputDir | Out-Null
    Copy-Item (Join-Path $source 'CMakeLists.txt'), (Join-Path $source 'viewer.cpp') $stage
    $bridge = Join-Path $stage 'bridge'
    New-Item -ItemType Directory -Force $bridge | Out-Null
    Copy-Item (Join-Path $source 'bridge\tulpar-i02-request.h') $bridge
    $tools = Join-Path $VisualStudio 'Common7\IDE\CommonExtensions\Microsoft\CMake'
    $third = Join-Path $SdkRoot 'sdk\3rd\win64_vc-14.5'
    $earth = Join-Path $third 'osgEarth\OSG-3.6.5'
    $prefix = "$SdkRoot\install;$third\OpenSceneGraph\3.6.5;$earth;$third\EnTT\3.16.0"
    $batch = Join-Path $stage 'build.cmd'
    @"
@echo off
call "$VisualStudio\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
"$tools\CMake\bin\cmake.exe" -S "$stage" -B "$buildDir" -G Ninja "-DCMAKE_MAKE_PROGRAM=$tools\Ninja\ninja.exe" -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_SCAN_FOR_MODULES=OFF -DCMAKE_TRY_COMPILE_CONFIGURATION=Release "-DCMAKE_PREFIX_PATH=$prefix" "-DosgEarth_DIR=$earth\lib\cmake\osgearth" || exit /b 1
"$tools\CMake\bin\cmake.exe" --build "$buildDir"
"@ | Set-Content -Encoding ASCII $batch
    & cmd.exe /d /c $batch
    exit $LASTEXITCODE
}

$env:SIMDIS_SDK_FILE_PATH = Join-Path $SdkRoot 'data\SIMDIS_SDK-Data'
$env:PATH = "$SdkRoot\install\bin;$env:PATH"
$env:GDAL_DATA = "$SdkRoot\install\data\GDAL"
$env:GDAL_DRIVER_PATH = "$SdkRoot\install\bin\gdalplugins"
$env:PROJ_DATA = "$env:SIMDIS_SDK_FILE_PATH\proj"
$env:PROJ_LIB = $env:PROJ_DATA
$exe = Join-Path $buildDir 'tulpar_viewer_prototype.exe'

function Invoke-Playback($Directory, $Name, $File, $ExpectedExit, $Mode) {
    $inputFile = Join-Path $stage "$Name.txt"
    Copy-Item -LiteralPath $File -Destination $inputFile
    $arguments = ('{0} "{1}"' -f $Mode, $inputFile).Trim()
    $process = Start-Process -FilePath $exe -ArgumentList $arguments -WorkingDirectory $stage -PassThru -Wait `
        -RedirectStandardOutput (Join-Path $Directory "$Name.stdout.txt") `
        -RedirectStandardError (Join-Path $Directory "$Name.stderr.txt")
    $process.ExitCode | Set-Content -Encoding ASCII (Join-Path $Directory "$Name.exit.txt")
    if ($process.ExitCode -ne $ExpectedExit) {
        throw "$Name exited with $($process.ExitCode), expected $ExpectedExit"
    }
}

if ($MockupDir) {
    $runRoot = [IO.Path]::GetFullPath($OutputDir).TrimEnd('\', '/') + [IO.Path]::DirectorySeparatorChar
    $mockupRoot = [IO.Path]::GetFullPath($MockupDir).TrimEnd('\', '/') + [IO.Path]::DirectorySeparatorChar
    if ($mockupRoot.StartsWith($runRoot, [StringComparison]::OrdinalIgnoreCase) -or
        $runRoot.StartsWith($mockupRoot, [StringComparison]::OrdinalIgnoreCase)) {
        throw 'Use a separate directory for mockup outputs'
    }
}
Invoke-Playback $OutputDir 'ns3' (Join-Path $OutputDir 'ns3-positions.txt') 0 '--ns3-run'
Invoke-Playback $OutputDir 'invalid' (Join-Path $OutputDir 'invalid-positions.txt') 1 '--ns3-run'
if ($MockupDir) {
    New-Item -ItemType Directory -Force $MockupDir | Out-Null
    Invoke-Playback $MockupDir 'mockup' (Join-Path $source 'mockups\two-nodes.txt') 0 ''
}
