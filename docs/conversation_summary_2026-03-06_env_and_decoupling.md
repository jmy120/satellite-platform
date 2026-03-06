# 会话总结（环境与解耦进度）- 2026-03-06

## 1. 目标与已完成工作

- 目标：推进 `Qt 前端 + 本地后端服务` 的进程级解耦。
- 已完成的代码改造（核心）：
  - 引入 `IGuiBackend` 边界，GUI 不直接调用核心仿真。
  - 引入任务接口 `IJobApi`，支持 `submit/status/artifacts` 语义。
  - 增加 HTTP 客户端后端（WinHTTP）和环境变量切换。
  - 新增 `scsp_job_service`（Windows）最小服务进程。
  - 服务端改为异步队列执行（`POST /jobs` 立即返回 queued）。
  - GUI 端改为轮询 `status` 后拉取 `artifacts`。

## 2. CMake 问题排查结果

- 已确认 `cmake` 可用：
  - `E:\Qt\Tools\CMake_64\bin\cmake.exe`（3.30.5）
- 旧 `build` 目录不可用原因：
  - 缓存绑定了历史 VS 路径（`CMakeCache.txt` 中的旧环境）。
- 已验证工具链可正常构建（非 GUI）：
  - 使用 Qt 自带 MinGW + Ninja 成功构建 `build_nogui`。
  - 成功产出：
    - `scsp.exe`
    - `scsp_job_service.exe`

## 3. Qt3D 组件现状

- 多次扫描后结论：当前磁盘未找到 `Qt63DCoreConfig.cmake`。
  - `E:\Qt` 未找到
  - `D:\Qt` 未找到
- 因此当前 GUI 构建失败的直接原因仍是：`Qt3D` 模块缺失（至少 CMake 包不可见）。

## 4. 当前阻塞与下一步

- 当前阻塞：GUI 依赖 `Qt 3DCore/3DRender/3DExtras`，本机 Qt 套件未提供可用 `Qt63DCore` CMake 配置。
- 可选下一步：
  1. 继续安装/切换到包含 Qt3D 的 Qt 套件后重试 GUI 构建。
  2. 把项目改为“Qt3D 可选”并临时关闭 3D 页面，先保证 GUI 主体可编译运行。

## 5. 相关文档

- 解耦进度：
  - `docs/decoupling_progress_2026-03-06.md`
- API 契约：
  - `docs/jobs_api_contract.md`
- 服务运行说明：
  - `docs/job_service_runbook.md`
