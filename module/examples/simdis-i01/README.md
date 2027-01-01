# Offline replay viewer (RSD Section 7.2)

The viewer shows a replay dataset in a SIMDIS scene with Dear ImGui panels. It reads `manifest.json`, `scenario.json` and `events.jsonl`, writes nothing and opens no network connection. It displays recorded data only and is never verification evidence.

- `replay-json`, `replay-dataset`, `replay-view`, `replay-coordinates`: loading, checks and the state at a selected time. They need only the C++ standard library; the suite `tulpar-viewer` tests them in CI.
- `replay-scene`, `replay-panels`, `viewer.cpp`: the SIMDIS scene, the panels and the program. They need SIMDIS SDK 1.25 on Windows, so CI does not build them.

A sample dataset is made with the following command. It is made up from the timelines of RSD Section 3.11; no simulation ran.

```sh
python3 scripts/make_sample_dataset.py --scenario module/sim/inputs/reference/scenario.json --out <dataset-dir>
```

`scripts/i00_windows.ps1` builds and runs the viewer from the repository root in PowerShell:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\i00_windows.ps1 -Program simdis-i01 -OutputDir <run-dir> -Build
powershell -ExecutionPolicy Bypass -File scripts\i00_windows.ps1 -Program simdis-i01 -OutputDir <run-dir> -Dataset <dataset-dir>
```

The program itself takes the dataset and, if wanted, the logical time in ms and the observer at the start:

```powershell
tulpar_viewer.exe <dataset-dir> 960000 UAV-12
```

The scene uses no map layer and no model file. An arrow stands for a UAV and a boat outline for a USV; the legend names both and the circles of the sensor profiles.
