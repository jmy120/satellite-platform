# Job Service Runbook

## 1) Build

- Target: `scsp_job_service` (Windows only)
- CMake target is defined in `CMakeLists.txt`.

## 2) Start Service

- Default bind: `127.0.0.1:18080`
- Optional env:
  - `SCSP_JOB_SERVICE_PORT` (default `18080`)

Example:

```bat
set SCSP_JOB_SERVICE_PORT=18080
.\scsp_job_service.exe
```

## 3) Start GUI in HTTP backend mode

- Required env:
  - `SCSP_GUI_BACKEND_MODE=http`
- Optional env:
  - `SCSP_JOB_API_BASE_URL` (default `http://127.0.0.1:18080`)

Example:

```bat
set SCSP_GUI_BACKEND_MODE=http
set SCSP_JOB_API_BASE_URL=http://127.0.0.1:18080
.\scsp_gui.exe
```

## 3.1) Start GUI in Mock backend mode (frontend-only)

- Required env:
  - `SCSP_GUI_BACKEND_MODE=mock`
- Behavior:
  - no `scsp_job_service` required
  - returns deterministic mock ephemeris for UI联调

Example:

```bat
set SCSP_GUI_BACKEND_MODE=mock
.\scsp_gui.exe
```

## 4) API Health Check (manual)

- Submit:
  - `POST http://127.0.0.1:18080/jobs`
- Query:
  - `GET http://127.0.0.1:18080/jobs/{id}`
- Artifacts:
  - `GET http://127.0.0.1:18080/jobs/{id}/artifacts`

## 5) Contract Test (automated)

- Build:

```bat
E:\Qt\Tools\CMake_64\bin\cmake.exe --build E:\scsp_source\build_quick3d --target scsp_job_service scsp_jobs_api_contract_test
```

- Run:

```bat
E:\scsp_source\scripts\run_jobs_api_contract_test.bat
```

- Expected output:
  - `[PASS] Jobs API contract v1 checks passed.`

## Notes

- Current service is minimal and single-process/single-loop.
- It accepts `POST /jobs` asynchronously:
  - request returns after enqueue (`queued`/`running`)
  - worker thread executes simulation in background
- Query completion via polling `GET /jobs/{id}` until terminal state.
- This is a functional bridge toward full process-level decoupling.
