@echo off
setlocal

set ROOT=%~dp0..
set BUILD=%ROOT%\build_quick3d
set TEST_EXE=%BUILD%\scsp_jobs_api_contract_test.exe
set SERVICE_EXE=%BUILD%\scsp_job_service.exe

if not exist "%TEST_EXE%" (
  echo Missing test executable: %TEST_EXE%
  echo Build first:
  echo   E:\Qt\Tools\CMake_64\bin\cmake.exe --build %BUILD% --target scsp_job_service scsp_jobs_api_contract_test
  exit /b 1
)

if not exist "%SERVICE_EXE%" (
  echo Missing service executable: %SERVICE_EXE%
  echo Build first:
  echo   E:\Qt\Tools\CMake_64\bin\cmake.exe --build %BUILD% --target scsp_job_service scsp_jobs_api_contract_test
  exit /b 1
)

"%TEST_EXE%" "%SERVICE_EXE%"
exit /b %errorlevel%
