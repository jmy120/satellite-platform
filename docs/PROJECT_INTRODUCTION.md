# 星座设计综合集成仿真验证平台 (SCSP) - 项目介绍文档

## 一、项目概述

本项目是一款用于**卫星星座设计与仿真验证**的综合性软件平台。系统采用模块化C++架构，支持从单星到大规模星座的轨道仿真、机动分析、覆盖性能评估等核心功能。

---

## 二、核心基础库板块

### 板块定位
基础库是整个仿真系统的"基石"，提供了向量运算、矩阵运算、时间系统、坐标转换、轨道计算等底层功能。所有上层模块都依赖于此板块。

### 核心文件清单

| 序号 | 文件路径 | 主要功能 |
|:----:|----------|----------|
| 1 | `src/core/types.h` | 定义核心数据结构（StateECI、EphemerisSample、WalkerDeltaConfig等） |
| 2 | `src/core/vec3.h` | 3D向量运算（加减乘除、点积、叉积、归一化） |
| 3 | `src/core/mat.h` | 矩阵运算（乘法、转置、逆矩阵） |
| 4 | `src/core/constants.h` | 物理常数（WGS84地球参数、引力常数μ、J2摄动系数等） |
| 5 | `src/core/time.h` + `src/core/time.cpp` | 时间系统（Unix时间↔儒略日、GMST计算） |
| 6 | `src/core/frames.h` + `src/core/frames.cpp` | 坐标系转换（ECI↔ECEF旋转矩阵） |
| 7 | `src/core/orbit.h` + `src/core/orbit.cpp` | 轨道计算（开普勒参数↔笛卡尔坐标、Walker Delta星座生成） |
| 8 | `src/core/thread_pool.h` + `src/core/thread_pool.cpp` | 线程池（并行计算支持） |

### 技术要点讲解

#### 1. 时间系统
文件：`src/core/time.h`、`src/core/time.cpp`

时间系统是轨道计算的关键。系统使用Unix时间戳（秒）作为统一时间基准，并支持与儒略日（Julian Date）的相互转换。

儒略日是从公元前4713年1月1日 UTC起算的天数，广泛用于天文学和轨道力学计算。

```cpp
// 关键函数
double unix_sec_to_julian_date(std::int64_t unix_sec);  // Unix时间转儒略日
double gmst_rad(std::int64_t unix_sec);                 // 计算格林尼治平恒星时（弧度）
```

GMST（格林尼治平恒星时）用于实现ECI（地心惯性坐标系）与ECEF（地心地固坐标系）之间的转换。由于地球自转，卫星在ECI坐标系中的位置需要考虑地球自转角度才能转换到ECEF坐标系。

#### 2. 坐标转换
文件：`src/core/frames.h`、`src/core/frames.cpp`

ECI坐标系是惯性坐标系（不随地球旋转），适合轨道力学计算；ECEF坐标系随地球旋转，适合地面站定位和导航应用。

```cpp
// 核心转换函数
Vec3 eci_to_ecef(const Vec3& r_eci, std::int64_t unix_sec);  // ECI转ECEF
Vec3 ecef_to_eci(const Vec3& r_ecef, std::int64_t unix_sec);  // ECEF转ECI
```

转换公式基于旋转矩阵：绕Z轴旋转GMST角。

#### 3. 轨道计算
文件：`src/core/orbit.h`、`src/core/orbit.cpp`

实现了开普勒轨道六参数与ECI状态（位置+速度）之间的双向转换：

- **开普勒参数**：半长轴(a)、离心率(e)、倾角(i)、升交点赤经(RAAN/Ω)、近地点幅角(ω)、真近点角(ν)
- **Walker Delta星座生成**：支持快速生成大规模星座配置

```cpp
// 核心函数
StateECI kepler_to_eci(const Keplerian& kep, double mu);     // 开普勒参数→ECI状态
Keplerian eci_to_kepler(const StateECI& s, double mu);        // ECI状态→开普勒参数
std::vector<std::pair<std::string, StateECI>> 
generate_walker_delta(const WalkerDeltaConfig& cfg, double mu, double earth_radius_m);  // Walker星座生成
```

---

## 三、动力学模型板块

### 板块定位
动力学模型是仿真系统的"引擎"，负责计算卫星在各种力作用下的运动状态。系统提供了多种精度级别的模型，用户可根据需求选择。

### 核心文件清单

| 序号 | 文件路径 | 主要功能 |
|:----:|----------|----------|
| 1 | `src/dynamics/models.h` | 动力学模型接口定义（IDynamicsModel抽象基类） |
| 2 | `src/dynamics/two_body.cpp` | 二体模型（仅中心引力，最简单） |
| 3 | `src/dynamics/j2.cpp` | J2摄动模型（考虑地球扁率） |
| 4 | `src/dynamics/cr3bp.cpp` | 地月限制性三体问题模型 |
| 5 | `src/dynamics/sgp4_wrapper.h` + `src/dynamics/sgp4_wrapper.cpp` | SGP4轨道传播封装 |

### 各模型详细说明

#### 1. 二体模型（Two-Body）
文件：`src/dynamics/two_body.cpp`

仅考虑地球对卫星的中心引力，忽略所有摄动。适用于快速估算或精度要求不高的场景。

**物理方程**：
```
加速度 a = -μ × r⃗ / r³
```
其中μ为地球引力参数（约3.986×10¹⁴ m³/s²），r⃗为位置向量。

#### 2. J2摄动模型
文件：`src/dynamics/j2.cpp`

在二体模型基础上加入J2摄动。J2是地球引力位球谐展开的第一阶带谐系数，反映地球的扁率（两极稍扁）。

**物理意义**：
- J2摄动导致轨道面旋转（升交点退化）
- 对于低轨卫星，这是最主要的摄动源
- 考虑J2后，位置精度可从公里级提升到米级

**J2系数**：J₂ ≈ 1.08263 × 10⁻³

#### 3. 地月三体模型（CR3BP）
文件：`src/dynamics/cr3bp.cpp`

模拟地月系统中的限制性三体问题，用于月球探测器轨道设计和拉格朗日点分析。

**特点**：
- 使用旋转坐标系（简化方程）
- 非量纲化单位系统
- 包含科里奥利力项

#### 4. SGP4模型
文件：`src/dynamics/sgp4_wrapper.h`、`src/dynamics/sgp4_wrapper.cpp`

美国空军开发的标准轨道预报模型，基于TLE数据传播轨道。适用于真实卫星数据的处理。

**输入**：TLE（两行轨道根数）
**输出**：卫星在TEME坐标系下的位置和速度

---

## 四、仿真引擎板块

### 板块定位
仿真引擎是系统的"总调度"，整合动力学模型和数值积分器，实现卫星轨道的时序仿真。支持多线程并行仿真多颗卫星。

### 核心文件清单

| 序号 | 文件路径 | 主要功能 |
|:----:|----------|----------|
| 1 | `src/sim/integrators.h` | 数值积分器接口定义 |
| 2 | `src/sim/integrators.cpp` | RK4和DoPri54积分器实现 |
| 3 | `src/sim/simulator.h` + `src/sim/simulator.cpp` | 仿真主程序（并行仿真引擎） |
| 4 | `src/sim/maneuver.h` + `src/sim/maneuver.cpp` | 机动模型（脉冲Δv） |

### 数值积分器详解

#### 1. RK4（4阶龙格-库塔）
文件：`src/sim/integrators.cpp`

固定步长积分器，每步需要4次导数计算。

**精度**：O(h⁴)，h为步长

**核心思想**：
```cpp
// 在区间[t, t+h]内计算4个斜率，加权平均
k1 = f(t, y)
k2 = f(t+h/2, y + k1*h/2)
k3 = f(t+h/2, y + k2*h/2)
k4 = f(t+h, y + k3*h)
y_new = y + (h/6)*(k1 + 2*k2 + 2*k3 + k4)
```

#### 2. DoPri54（Dormand-Prince 5(4)）
文件：`src/sim/integrators.cpp`

自适应步长积分器，同时计算5阶和4阶解，用4阶解估计误差，动态调整步长。

**特点**：
- 精度：O(h⁵)
- 复杂动力学区域自动用小步长
- 平滑区域自动用大步长
- MATLAB中ode45使用的同款算法

**步长调整策略**：
- 误差 < 容限：接受步长，可能增大下一步
- 误差 > 容限：拒绝步长，减小步长重算

### 仿真主程序
文件：`src/sim/simulator.cpp`

```cpp
SimResult run_simulation(
    const SimConfig& cfg,                              // 仿真配置
    const std::vector<Satellite>& sats,               // 卫星列表
    const std::unordered_map<std::string, 
        std::vector<ManeuverEvent>>& maneuvers_by_sat // 机动事件
);
```

**仿真流程**：
1. 根据配置创建动力学模型（TwoBody/J2/CR3BP/SGP4）
2. 创建数值积分器（RK4/DoPri54）
3. 创建线程池
4. 对每颗卫星分配工作线程
5. 主循环：积分 → 采样 → 存储
6. 收集结果

### 机动模型
文件：`src/sim/maneuver.h`、`src/sim/maneuver.cpp`

**脉冲机动**：假设推进系统瞬时产生速度变化Δv

```cpp
// 状态更新
v_new = v_old + Δv
r_new = r_old
```

---

## 五、数据读写板块

### 板块定位
数据读写模块负责与外部系统的数据交互，支持TLE轨道数据导入、仿真结果导出、场景配置保存等功能。

### 核心文件清单

| 序号 | 文件路径 | 主要功能 |
|:----:|----------|----------|
| 1 | `src/io/tle.h` + `src/io/tle.cpp` | TLE（Two-Line Element）文件读取 |
| 2 | `src/io/csv.h` + `src/io/csv.cpp` | CSV格式数据导出 |
| 3 | `src/io/fs.h` + `src/io/fs.cpp` | 跨平台文件系统操作 |
| 4 | `src/app/scenario_loader.h` + `src/app/scenario_loader.cpp` | 场景配置（JSON）加载/保存 |

### 各模块功能说明

#### 1. TLE数据读取
文件：`src/io/tle.h`

TLE（Two-Line Element）是NORAD（北美防空司令部）开发的卫星轨道数据格式，全球最广泛使用的卫星轨道数据标准。

**TLE示例**：
```
ISS (ZARYA)
1 25544U 98067A   08264.51782528 -.00002182  00000-0 -11606-4 0  2927
2 25544  51.6416 208.9163 0006703  35.0884 325.0284 15.72125391563537
```

包含：卫星编号、轨道倾角、升交点赤经、离心率、近地点幅角、平近点角、平运动、历元等。

#### 2. CSV数据导出
文件：`src/io/csv.h`

用于导出仿真结果（星历数据），便于与Python、MATLAB、Excel等工具进行数据交换。

**输出格式**：
```csv
t_sec,rx_m,ry_m,rz_m,vx_mps,vy_mps,vz_mps
0,6778137,0,0,0,7546.8,0
60,6712345,1234567,890123,100,7456.2,50
```

#### 3. 文件系统工具
文件：`src/io/fs.h`

提供跨平台的文件系统操作：
- `ensure_dir()`：确保目录存在
- `join()`：路径拼接（自动处理分隔符）

#### 4. 场景配置管理
文件：`src/app/scenario_loader.h`

使用JSON格式保存和加载仿真场景，包含：
- 时间配置（历元、持续时间、采样间隔）
- 卫星配置（单星或星座）
- 地面目标
- 分析参数
- 机动事件

```json
{
  "epoch_utc": "2026-01-01T00:00:00Z",
  "duration_sec": 86400,
  "step_sec": 60,
  "constellations": [
    {
      "name": "starlink",
      "planes": 24,
      "sats_per_plane": 60,
      "altitude_m": 550000,
      "inclination_deg": 53.0
    }
  ]
}
```

---

## 六、项目技术架构总结

### 模块依赖关系

```
┌─────────────────────────────────────────┐
│           应用层 / GUI层                 │
├─────────────────────────────────────────┤
│  仿真引擎（sim）  │  数据读写（io/app）   │
├─────────────────────────────────────────┤
│         动力学模型（dynamics）           │
├─────────────────────────────────────────┤
│           核心基础库（core）             │
└─────────────────────────────────────────┘
```

### 技术特点

1. **面向对象设计**：使用抽象接口（IDynamicsModel、Integrator）便于扩展
2. **模块化架构**：各模块独立，可单独测试和使用
3. **多精度模型**：从简单二体到复杂三体，满足不同需求
4. **自适应积分**：DoPri54自动调整步长，平衡精度和效率
5. **多线程并行**：支持大规模星座并行仿真
6. **数据格式标准化**：支持TLE、CSV、JSON等通用格式

### 适用场景

- 卫星星座设计（如Starlink、OneWeb）
- 轨道仿真验证
- 覆盖性能分析
- 机动规划与仿真
- 与真实TLE数据对比验证
- 月球探测器轨道设计（CR3BP）

---

## 七、快速开始指南

### 1. 核心库示例代码
```cpp
#include "core/orbit.h"
#include "core/constants.h"

using namespace scsp;

// 生成Walker Delta星座
WalkerDeltaConfig cfg;
cfg.name = "demo";
cfg.planes = 4;
cfg.sats_per_plane = 12;
cfg.altitude_m = 780000;  // 780km
cfg.inclination_deg = 98.2;  // 太阳同步轨道
cfg.phasing = 1;

auto sats = scsp::orbit::generate_walker_delta(cfg, 
    scsp::constants::MU_EARTH, 
    scsp::constants::WGS84_RADIUS_M);
```

### 2. 运行仿真示例
```cpp
SimConfig sim_cfg;
sim_cfg.epoch_unix = 1735689600;  // 2026-01-01
sim_cfg.duration_sec = 86400;      // 1天
sim_cfg.step_sec = 60;              // 1分钟采样
sim_cfg.model = DynamicsModelType::J2;
sim_cfg.integ.adaptive = true;
sim_cfg.threads = 4;

SimResult result = run_simulation(sim_cfg, sats, {});
```

---

*本文档详细介绍了星座设计综合集成仿真验证平台的各个功能板块及对应文件，可作为项目介绍或开发入门指南使用。*
