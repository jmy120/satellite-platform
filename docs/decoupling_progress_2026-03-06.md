# Decoupling Progress (2026-03-06)

## Scope

This note summarizes the decoupling work completed so far for:
- Qt GUI vs core simulation
- in-process backend vs local HTTP service backend

## Completed Changes

### 1) GUI no longer directly calls simulator/scenario loader

- Introduced GUI backend boundary:
  - `src/app/gui_backend.h`
  - `src/app/gui_backend.cpp`
- `MainWindow` now depends on `IGuiBackend` and uses injected backend instance.

### 2) DTO boundaries introduced

- App-side DTOs:
  - `src/app/gui_dto.h`
- GUI-side view models:
  - `src/gui/view_models.h`
- `MainWindow` performs explicit conversion between app DTO and GUI view model.

### 3) Job-style API abstraction introduced

- Added task API abstraction with minimal endpoints mapping:
  - `src/app/job_api.h`
  - `src/app/job_api.cpp`
- APIs:
  - submit
  - status
  - artifacts

### 4) In-process and HTTP backend modes

- `SCSP_GUI_BACKEND_MODE`:
  - unset/default: in-process
  - `http`: local HTTP mode
- `SCSP_JOB_API_BASE_URL`:
  - default `http://127.0.0.1:18080`

### 5) Local job service process added (Windows)

- New executable source:
  - `src/app/job_service_main.cpp`
- Provides minimal endpoints:
  - `POST /jobs`
  - `GET /jobs/{id}`
  - `GET /jobs/{id}/artifacts`
- Execution model:
  - async queue + worker thread (`POST /jobs` returns immediately)

### 6) Build system updates

- Added new sources to `scsp_core` and GUI target references.
- Added `scsp_job_service` executable on Windows.
- Added Windows link deps:
  - `winhttp` (for HTTP client)
  - `ws2_32` (for job service socket server)

## Docs Added/Updated

- API contract:
  - `docs/jobs_api_contract.md`
- Service runbook:
  - `docs/job_service_runbook.md`
- This progress summary:
  - `docs/decoupling_progress_2026-03-06.md`

## Newly Completed (Contract Hardening)

- Frozen API contract to `v1`:
  - required fields, error shape, HTTP status behavior, and state-transition rules.
- Fixed runbook mismatch:
  - corrected to async enqueue + worker execution model.
- Added executable contract test target:
  - `scsp_jobs_api_contract_test` (`src/tests/jobs_api_contract_test.cpp`)
  - validates `POST /jobs`, `GET /jobs/{id}`, `GET /jobs/{id}/artifacts`, unknown route, unknown job.
- Added one-click test runner:
  - `scripts/run_jobs_api_contract_test.bat`
- Added frontend-only backend mode:
  - `SCSP_GUI_BACKEND_MODE=mock` (no service process required)
- Added CTest registration:
  - test name `jobs_api_contract_v1`

## Current Status

- Architecture is now ready for process-level separation path.
- GUI can route through local HTTP backend mode.
- Service process skeleton is implemented and wired in build config.
- GUI simulation action now polls job status before fetching artifacts.

## Known Limits

- No compile/runtime verification was executed in this environment because `cmake` is unavailable in the current shell.
- Current job service is a minimal single-loop server implementation intended as a transitional step.
