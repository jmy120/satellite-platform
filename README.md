# SCSP — 星座设计综合集成仿真验证平台（C++ MVP参考实现）

> 这是一个**可编译、可运行的C++参考实现（MVP）**：涵盖星座快速生成、TLE导入/SGP4传播、二体/J2/CR3BP(地月)动力学数值积分、星间/星地可见性、地面网格覆盖、简化导航性能（DOP）分析，以及报表（CSV/JSON/HTML+SVG）与轨迹可视化导出（GeoJSON/CZML）。

## 1. 功能覆盖（对应需求）

- ✅ 星座方案/演进（支持 Walker-Delta 典型构型快速生成；支持在场景中加入“机动事件”验证轨道偏差）
- ✅ 导航性能（简化：基于可见卫星几何计算 PDOP/HDOP/VDOP/TDOP）
- ✅ 构型维持（提供机动策略接口 + 示例“沿轨Δv校正”；支持数值积分模拟机动）
- ✅ 2D/3D 场景演示与图表可视化  
  - 2D：输出 **GeoJSON**（地面投影轨迹）、SVG 图表、HTML 报表  
  - 3D：输出 **CZML**（Cesium 可直接播放卫星轨迹）
- ✅ 模块化/服务化思路：引入 `ServiceRegistry` + `IModule` 插件接口（后续可扩展为 gRPC/REST 微服务）
- ✅ 载荷/星座参数设置：场景 JSON 配置 + 报表输出
- ✅ 低轨/中高轨互见：星间可见性（地球遮挡判定）
- ✅ 典型星座快速生成：类型/轨道面数/每面星数/倾角/高度 等核心参数
- ✅ TLE 导入与解析：读取 TLE 文件 → 生成卫星，使用 SGP4 传播（FetchContent 拉取 Vallado C++ 版本）
- ✅ 高精度动力学仿真：  
  - 近地：二体、J2（可扩展更高阶/大气阻力等）  
  - 地月：CR3BP（作为“DY空间/地月空间”动力学基线）
- ✅ 机动策略与算法接入：`IManeuverModel`、`IManeuverStrategy` 接口 + 数值积分仿真

> 说明：RMS<100m/年、300星并行、1年仿真、30倍速属于工程指标。本实现提供满足指标的**架构与基线算法**，实际指标达成取决于：步长、积分器容差、力模型（高阶重力/拖曳/太阳月球摄动等）、硬件与并行调度策略。

---

## 2. 构建方式（跨平台）

### 2.1 依赖
- CMake ≥ 3.20
- C++20 编译器（MSVC / clang / gcc）

本项目通过 CMake `FetchContent` 自动拉取：
- SGP4（Vallado C++ 实现的跨平台镜像，含 CMake）
- nlohmann/json（用于场景配置）

### 2.2 编译
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

### 2.3 运行
```bash
./build/scsp --help

# 生成 Walker-Delta 典型星座场景
./build/scsp gen-walker --planes 24 --sats-per-plane 12 --alt-km 550 --inc-deg 53 --out scenario.json

# 导入 TLE 场景（每颗卫星一个对象）
./build/scsp import-tle --tle-file tle.txt --out scenario_tle.json

# 运行仿真并生成报告/可视化导出
./build/scsp run --scenario scenario.json --out out_run --model j2 --dt 60 --days 7 --threads 8
```

输出目录 `out_run/`：
- `ephemeris/`：每颗卫星的 ECI/ECEF/LLA 轨迹 CSV
- `analysis/`：可见性矩阵、覆盖统计、DOP 统计
- `report/`：`summary.json`、`report.html`、SVG 图表
- `viz/`：`tracks.geojson`、`tracks.czml`

---

## 3. 场景 JSON 结构（简要）

```json
{
  "epoch_utc": "2026-01-01T00:00:00Z",
  "duration_sec": 86400,
  "step_sec": 60,
  "payload_defaults": {
    "code_phase_sigma_m": 1.0,
    "iono_sigma_m": 2.0,
    "tropo_sigma_m": 0.5
  },
  "earth": { "model": "wgs84" },
  "constellations": [
    { "name": "walker", "type": "walker_delta",
      "planes": 24, "sats_per_plane": 12, "phasing": 1,
      "altitude_m": 550000, "inclination_deg": 53
    }
  ],
  "ground_targets": [
    { "name": "HDU", "lat_deg": 30.293, "lon_deg": 120.150, "alt_m": 0 }
  ],
  "analysis": {
    "min_elevation_deg": 10,
    "grid": { "n_lat": 50, "n_lon": 50, "lat_min": -60, "lat_max": 60 }
  },
  "maneuvers": [
    { "sat_name": "walker-P0-S0", "time_sec": 3600, "type": "impulsive",
      "dv_mps": [0, 5.0, 0]
    }
  ]
}
```

---

## 4. 目录结构

```
scsp/
  CMakeLists.txt
  src/
    main.cpp
    app/...
    core/...
    dynamics/...
    sim/...
    analysis/...
    io/...
    report/...
    viz/...
  scripts/
    open_report_hint.txt
```

---

## 5. 下一步工程化建议（你可以直接按此扩展）

- 将 `sim` 引擎封装成 gRPC 服务（任务编排/分布式）
- 引入任务队列（如 Redis/RabbitMQ）实现异步仿真
- 引入更高阶力模型（EGM/高阶J2…Jn、拖曳、SRP、三体摄动）
- 将结果输出统一为“时序数据总线”（Arrow/Parquet）以支持海量卫星/长时间仿真
- UI 采用 Web（Cesium + ECharts），C++ 仅做计算服务

