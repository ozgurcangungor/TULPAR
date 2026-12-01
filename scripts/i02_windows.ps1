# SIMDIS integration gate I-02 (TULPAR-129, RSD-SIM-03d), Windows side of the request round trip.
# The viewer built by scripts/i01_windows.ps1 -Build writes the allow-listed test requests; ns-3
# (scripts/i02_round_trip.sh) applies them through the scenario controller; the viewer then replays
# the resulting positions. Check the run directory with scripts/i02_check.py --verify-viewer.
#
#   -Request   write i02-a.request.txt and i02-b.request.txt with the viewer
#   -Playback  replay i02-a.positions.txt and i02-b.positions.txt with the viewer
param(
    [Parameter(Mandatory=$true)][string]$RunDir,
    [string]$SdkRoot = "$env:USERPROFILE\Desktop\SimdisSDK",
    [switch]$Request,
    [switch]$Playback
)
$ErrorActionPreference = 'Stop'
$stage = Join-Path $env:TEMP 'TULPAR-I01'
$exe = Join-Path $stage 'build\tulpar_viewer_prototype.exe'
if (-not (Test-Path $exe)) { throw "Build the viewer first: scripts\i01_windows.ps1 -OutputDir <dir> -Build" }
$env:SIMDIS_SDK_FILE_PATH = Join-Path $SdkRoot 'data\SIMDIS_SDK-Data'
$env:PATH = "$SdkRoot\install\bin;$env:PATH"
$env:GDAL_DATA = Join-Path $SdkRoot 'install\data\GDAL'
$env:GDAL_DRIVER_PATH = Join-Path $SdkRoot 'install\bin\gdalplugins'
$env:PROJ_DATA = Join-Path $env:SIMDIS_SDK_FILE_PATH 'proj'
$env:PROJ_LIB = $env:PROJ_DATA

function Invoke-Viewer($Name, $Arguments) {
    $process = Start-Process -FilePath $exe -ArgumentList $Arguments -WorkingDirectory $stage -PassThru -Wait `
        -RedirectStandardOutput (Join-Path $RunDir "$Name.stdout.txt") `
        -RedirectStandardError (Join-Path $RunDir "$Name.stderr.txt")
    $process.ExitCode | Set-Content -Encoding ASCII (Join-Path $RunDir "$Name.exit.txt")
    if ($process.ExitCode -ne 0) { throw "$Name exited with $($process.ExitCode)" }
}

foreach ($id in 'i02-a', 'i02-b') {
    if ($Request) {
        Invoke-Viewer "$id.request" ('--request-pause "{0}" {1}' -f (Join-Path $RunDir "$id.request.txt"), $id)
    }
    if ($Playback) {
        $copy = Join-Path $stage "$id.positions.txt"
        Copy-Item -LiteralPath (Join-Path $RunDir "$id.positions.txt") -Destination $copy
        Invoke-Viewer "$id.playback" ('--ns3-run "{0}"' -f $copy)
    }
}
