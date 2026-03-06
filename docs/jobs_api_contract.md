# Jobs API Contract v1 (Frozen)

This document freezes the local backend API used by GUI and service.

## Version and Compatibility

- Contract version: `v1`
- Backward compatibility rule:
  - Existing response fields in `v1` must not be renamed or removed.
  - New fields are allowed only as optional additive fields.

## Common Rules

- Content-Type:
  - Request: `application/json` for `POST /jobs`
  - Response: `application/json`
- Job state enum:
  - `"queued" | "running" | "succeeded" | "failed"`
- Terminal states:
  - `succeeded`, `failed`
- Error response body:
  - `{ "error": "<message>" }`

## 1) Submit Job

- Method: `POST`
- Path: `/jobs`
- Request body (required JSON object):
  - Scenario payload equivalent to `Scenario` in `src/app/scenario_loader.h`
  - Minimal required fields for valid simulation:
    - `satellites` (non-empty)
- Success response:
  - HTTP `200`
  - Body:
    - `id: string` (required)
    - `state: "queued" | "running" | "succeeded" | "failed"` (required)
    - `error: string` (optional, only for failure cases)
- Failure response:
  - HTTP `400` with `{ "error": ... }`

## 2) Query Job Status

- Method: `GET`
- Path: `/jobs/{id}`
- Success response:
  - HTTP `200`
  - Body:
    - `id: string` (required)
    - `state: "queued" | "running" | "succeeded" | "failed"` (required)
    - `error: string` (optional)
- Failure response:
  - HTTP `400` when job does not exist or request is invalid
  - Body `{ "error": ... }`

## 3) Fetch Job Artifacts

- Method: `GET`
- Path: `/jobs/{id}/artifacts`
- Success response:
  - HTTP `200`
  - Body:
    - `files: string[]` (required, may be empty)
    - `ephemeris: object` (required)
      - key: satellite name
      - value: sample array
        - `t_sec: number`
        - `position_m: { "x": number, "y": number, "z": number }`
        - `velocity_mps: { "x": number, "y": number, "z": number }`
- Failure response:
  - HTTP `400` if job not found or not yet `succeeded`
  - Body `{ "error": ... }`

## 4) Status Transition Contract

- Allowed transition sequence:
  - `queued -> running -> succeeded`
  - `queued -> running -> failed`
- Transitional shortcuts are allowed:
  - `queued -> succeeded`
  - `running -> failed`
- Once terminal (`succeeded` or `failed`), state must not change.

## 5) Runtime Binding

- GUI backend mode:
  - default: in-process (`SCSP_GUI_BACKEND_MODE` unset)
  - HTTP mode: `SCSP_GUI_BACKEND_MODE=http`
  - Mock mode: `SCSP_GUI_BACKEND_MODE=mock` (frontend integration without service process)
- HTTP base URL:
  - `SCSP_JOB_API_BASE_URL` (default `http://127.0.0.1:18080`)
- Service:
  - `scsp_job_service` must be running before GUI uses HTTP mode.
