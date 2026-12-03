# SIMDIS integration gate I-04 (TULPAR-131, RSD-SIM-03f), Windows side. While
# scripts/i04_simulator.sh runs ns-3 in real time, the SIMDIS viewer built by
# scripts/i01_windows.ps1 -Build connects to the bridge relay, takes FirstFrames live frames and
# disconnects (the cut). After CutSeconds a second viewer connects, receives the latest complete
# frame (the snapshot) and the live frames until ns-3 ends. Check RunDir with scripts/i04_check.py.
param(
    [Parameter(Mandatory=$true)][string]$RunDir,
    [string]$BridgeHost = '127.0.0.1',
    [int]$Port = 47100,
    [int]$FirstFrames = 5,
    [int]$CutSeconds = 6,
    [string]$SdkRoot = "$env:USERPROFILE\Desktop\SimdisSDK"
)
$ErrorActionPreference = 'Stop'
$stage = Join-Path $env:TEMP 'TULPAR-I01'
$exe = Join-Path $stage 'build\tulpar_viewer_prototype.exe'
if (-not (Test-Path $exe)) { throw "Build the viewer first: scripts\i01_windows.ps1 -OutputDir <dir> -Build" }
New-Item -ItemType Directory -Force $RunDir | Out-Null
$env:SIMDIS_SDK_FILE_PATH = Join-Path $SdkRoot 'data\SIMDIS_SDK-Data'
$env:PATH = "$SdkRoot\install\bin;$env:PATH"
$env:GDAL_DATA = Join-Path $SdkRoot 'install\data\GDAL'
$env:GDAL_DRIVER_PATH = Join-Path $SdkRoot 'install\bin\gdalplugins'
$env:PROJ_DATA = Join-Path $env:SIMDIS_SDK_FILE_PATH 'proj'
$env:PROJ_LIB = $env:PROJ_DATA

function Invoke-Viewer($Name, $Frames) {
    $process = Start-Process -FilePath $exe -ArgumentList "--live $BridgeHost $Port $Frames" `
        -WorkingDirectory $stage -PassThru -Wait `
        -RedirectStandardOutput (Join-Path $RunDir "$Name.stdout.txt") `
        -RedirectStandardError (Join-Path $RunDir "$Name.stderr.txt")
    $process.ExitCode | Set-Content -Encoding ASCII (Join-Path $RunDir "$Name.exit.txt")
    if ($process.ExitCode -ne 0) { throw "$Name exited with $($process.ExitCode)" }
}

Invoke-Viewer 'viewer-a' $FirstFrames
Start-Sleep -Seconds $CutSeconds
Invoke-Viewer 'viewer-b' 0
