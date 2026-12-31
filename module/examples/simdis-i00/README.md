# SIMDIS integration gate I-00 (TULPAR-29, TULPAR-127)

I-00: "Build the SDK example; open an empty 3D scene". Pass condition: "Window opens; dependencies load". The gate runs on Windows, so CI cannot run it. The SDK, its build and the run outputs stay outside the repository. Only this program, the script and the run records are kept here.

## SDK

- SIMDIS SDK 1.25, <https://github.com/USNavalResearchLaboratory/simdissdk>, commit `93ea92855556c101f5fe121a6f6219025612ac59`.
- Release archives from the `simdissdk-1.25` release, checked by SHA-256 in the script: `SIMDIS_SDK_3rd_win64_vc-14.5.zip` (third-party pack: OpenSceneGraph 3.6.5, osgEarth, EnTT, Qt and others) and `SIMDIS_SDK-Data.zip`.
- Visual Studio 2026 Community with the C++ workload, and its bundled CMake and Ninja. Release, x64. The SDK sources are not modified.

## Steps (PowerShell, from the repository root)

```powershell
# 1. SDK: clone at the pinned commit, fetch and verify the archives, build and install
powershell -ExecutionPolicy Bypass -File scripts\i00_windows.ps1 -OutputDir <run-dir> -Setup
# 2. Build this program against the installed SDK
powershell -ExecutionPolicy Bypass -File scripts\i00_windows.ps1 -OutputDir <run-dir> -Build
# 3. Run it; writes <run-id>.json, .stdout.txt and .stderr.txt to <run-dir>
powershell -ExecutionPolicy Bypass -File scripts\i00_windows.ps1 -OutputDir <run-dir> -RunId <run-id>
```

`-SdkRoot` defaults to `%USERPROFILE%\Desktop\SimdisSDK` and holds `sdk`, `build`, `install`, `data` and `downloads`. The offline viewer prototype (`module/examples/simdis-i01`) is built and run against the same installed SDK with `-Program simdis-i01`; it plays its synthetic position file and opens no network connection.

The program opens a native 800 x 600 window with an empty scene and renders for 8 s. It exits with 0 when the window realizes, the scene holds no drawable and at least 12 frames are rendered. The run fails if the SDK is not at the pinned commit.

## Run records

`records/<run-id>.json` holds the program (the gate in the record of 1 December 2026), the SDK version and commit, the exit code, the program output and the SHA-256 of the built program and of `main.cpp`. Viewer output is display only and never verification evidence.
