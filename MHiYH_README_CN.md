# MHiYH SKSE NG Project

这是 **My Home Is Your Home SKSE NG** 的原生 SKSE/CommonLibSSE-NG 后端工程，用于 Skyrim Special Edition 与 Anniversary Edition。

本仓库主要包含 Mod 的 C++ DLL 数据层，以及供 Papyrus 调用的 Native 接口声明。当前源代码版本为 **0.2.0**，构建产物为 `MHiYH.dll`。

> 本仓库并不是完整的可游玩 Mod 安装包。配套的 `MHiYH.esl`、Quest、AI Package、对话记录、已编译 Papyrus 脚本和发布文件由其他构建流程生成并单独打包。

[English README](README.md)

## 当前功能

- 使用固定容量的原生数据库，最多登记 **1,000 名 Resident**。
- 为每名 Resident 分配稳定的 `0–999` Slot。
- 分别保存以下四类 Marker 数据：
  - Home
  - Sleep
  - Work
  - Guard
- 为每名 Resident 预留 Home、Sleep、Work、Guard 的独立 Schedule 数据。
- 提供 Papyrus Native API，用于：
  - 登记与注销 Resident；
  - 查询 Resident 状态与 Slot；
  - 设置、读取和清除 Marker；
  - 保存和读取 Schedule；
  - 查询 Home Package 是否允许执行。
- 通过运行时 `ExtraLinkedRef`，让共享 ESL Package 能够为不同 Actor 解析各自独立的目标 Marker。
- 使用 SKSE co-save 序列化原生数据库，并在加载存档时执行 FormID 重映射。
- 在读取存档后自动修复 Actor 的运行时 Linked Reference。
- 基于 CommonLibSSE-NG 构建，兼容多个 Skyrim SE/AE Runtime。

## 当前 Schedule 状态

当前 `0.2.0` 代码已经能够在原生数据库中保存和读取 Schedule 配置，但**尚未根据游戏时间动态填充或清除对应 Quest Alias**。

每名 Resident 当前默认保存的 Schedule 数据如下：

| 行为 | 开始时间 | 结束时间 | 默认启用 | Radius |
|---|---:|---:|:---:|---:|
| Home | 00:00 | 24:00 | 是 | 1024 |
| Sleep | 22:00 | 07:00 | 是 | 256 |
| Work | 09:00 | 17:00 | 是 | 512 |
| Guard | 07:00 | 22:00 | 是 | 512 |

当前版本中的 Schedule 仅作为数据字段保存。动态 Schedule Evaluator、按时间维护 Quest Alias，以及 SkyUI MCM 配置功能将在后续版本中实现。

## 架构

DLL 负责原生持久数据与运行时 Linked Reference；ESL 和 Papyrus Controller 负责创建 Marker、管理 Quest Alias，以及驱动 Actor 重新计算 AI Package。

```text
Papyrus / ESL Controller
        │
        ├─ 创建运行时 XMarker
        ├─ 登记 Resident
        ├─ 填充对应 Quest Alias
        └─ 调用 Actor.EvaluatePackage()
        │
        ▼
MMTYHNative Papyrus API
        │
        ├─ 原生 Resident 数据库
        ├─ Marker 与 Schedule 存储
        ├─ ExtraLinkedRef 管理
        └─ SKSE co-save 序列化
        │
        ▼
ESL 中的共享 AI Package
为不同 Actor 解析各自的 Home / Sleep / Work / Guard Marker
```

DLL 有意避免：

- 修改 ActorBase 的 Package 数组；
- 在运行时修改 Alias Package Data；
- 动态创建 Quest、Package 或插件 Record。

## Marker 类型

Papyrus Native API 使用以下整数表示 Marker 类型：

| 数值 | Marker 类型 |
|---:|---|
| `0` | Home |
| `1` | Sleep |
| `2` | Work |
| `3` | Guard |

`LinkedRefs.cpp` 会从 `MHiYH.esl` 中读取以下 Keyword：

| Local FormID | 用途 |
|---:|---|
| `0x801` | Home Marker Link |
| `0x802` | Sleep Marker Link |
| `0x803` | Work Marker Link |
| `0x804` | Guard Marker Link |

因此，配套 ESL 中这些 Keyword 的 Local FormID 必须与 DLL 保持一致。

## Papyrus Native API

Native Script 类名固定为：

```text
MMTYHNative
```

Papyrus 声明文件位于：

```text
Scripts/Source/MMTYHNative.psc
```

### Resident Registry

```papyrus
Int Function RegisterActor(Actor akActor) Global Native
Bool Function UnregisterActor(Actor akActor) Global Native
Bool Function IsRegistered(Actor akActor) Global Native
Int Function GetSlot(Actor akActor) Global Native
Int Function GetRegisteredCount() Global Native
```

`RegisterActor()` 成功时返回稳定 Slot；失败时返回无效值。后续 ESL/Papyrus 逻辑可使用该 Slot 定位对应 Quest Alias。

### Marker 管理

```papyrus
Bool Function SetMarker(Actor akActor, Int aiKind, ObjectReference akMarker) Global Native
Bool Function SetMarkerLink(Actor akActor, Int aiKind, ObjectReference akMarker, Keyword akKeyword) Global Native
Bool Function ClearMarker(Actor akActor, Int aiKind) Global Native
Bool Function ClearMarkerLink(Actor akActor, Int aiKind, Keyword akKeyword) Global Native
ObjectReference Function GetMarker(Actor akActor, Int aiKind) Global Native
Bool Function HasMarker(Actor akActor, Int aiKind) Global Native
```

`SetMarkerLink()` 会在一次调用中同时：

1. 将 Marker 写入原生数据库；
2. 为 Actor 设置对应 Keyword 的运行时 Linked Reference。

如果 Linked Reference 设置失败，数据库中的 Marker 改动会回滚，避免数据库与游戏运行时状态不一致。

### Schedule 存储

```papyrus
Bool Function SetSchedule(Actor akActor, Int aiKind, Int aiStartHour, Int aiEndHour, Bool abEnabled, Float afRadius) Global Native
Int Function GetScheduleStart(Actor akActor, Int aiKind) Global Native
Int Function GetScheduleEnd(Actor akActor, Int aiKind) Global Native
Bool Function IsScheduleEnabled(Actor akActor, Int aiKind) Global Native
Float Function GetScheduleRadius(Actor akActor, Int aiKind) Global Native
```

当前 Schedule 输入要求：

- `Start Hour`：`0–23`；
- `End Hour`：`0–24`；
- 开始时间与结束时间不能相同；
- Radius 必须为有限且不小于 `0` 的数值。

当前版本只负责保存这些字段，不会自动根据时间改变 Quest Alias。

### 其他函数

```papyrus
Bool Function AreHomePackagesAllowed(Actor akActor) Global Native
Function ResetDatabase() Global Native
```

`AreHomePackagesAllowed()` 当前仅在以下条件同时满足时返回 `true`：

- Actor 已登记；
- Actor 当前不是 Player Teammate。

`ResetDatabase()` 会清空 DLL 运行时数据库，应谨慎调用。

## Linked Reference 机制

每名 Resident 可以通过不同 Keyword 绑定独立的运行时 Marker：

```text
Actor
├─ Home Keyword  → Home Marker
├─ Sleep Keyword → Sleep Marker
├─ Work Keyword  → Work Marker
└─ Guard Keyword → Guard Marker
```

ESL 中的共享 Package 不需要为每个 Resident 保存独立位置。Package 通过对应 Named Linked Reference，在执行时解析当前 Actor 自己的 Marker。

存档加载完成后，DLL 会在 SKSE `kPostLoadGame` 消息中调用 Linked Reference 修复逻辑，根据 co-save 数据重新建立这些运行时绑定。

## 序列化

插件通过 SKSE co-save 保存已登记 Resident。

当前序列化标识：

```text
Unique ID:  MYHM
Record:     DATA
Version:    1
```

保存内容包括：

- Actor Reference FormID；
- Actor Base FormID；
- 稳定 Slot；
- Home、Sleep、Work、Guard Marker 数据；
- Marker 所在 Cell 与 Worldspace FormID；
- Marker 坐标与旋转；
- Schedule 配置。

加载时，DLL 会通过 SKSE Serialization Interface 重映射 FormID。无法解析或已经失效的 Actor/Reference 不应继续作为有效记录使用。

开始新游戏、返回主菜单或加载不同存档时，Revert 回调会清空当前原生数据库，避免不同存档之间残留数据。

## 环境要求

- Windows 10 或更高版本；
- Visual Studio 2022；
- MSVC v143 Toolset `14.38.33130`；
- CMake 3.24 或更高版本；
- vcpkg；
- CommonLibSSE-NG；
- 支持 C++23 的编译器。

仓库已经包含：

- `vcpkg.json`；
- `vcpkg-configuration.json`；
- `triplets/x64-windows-v143.cmake`。

自定义 Triplet 会将工程及静态依赖固定到 MSVC `14.38.33130`，用于避免不同 MSVC STL ABI 版本混用时出现类似以下链接错误：

```text
unresolved external symbol __std_search_1
```

## 构建

在仓库根目录打开 PowerShell。

如果此前的 `build` 目录曾使用其他 MSVC 小版本配置，应先完整删除：

```powershell
Remove-Item -Recurse -Force .\build -ErrorAction SilentlyContinue
```

配置工程。请根据本机环境修改 vcpkg 路径：

```powershell
cmake -S . -B build `
  -G "Visual Studio 17 2022" `
  -A x64 `
  -T "v143,version=14.38.33130" `
  -DCMAKE_TOOLCHAIN_FILE=C:/dev/vcpkg/scripts/buildsystems/vcpkg.cmake `
  -DVCPKG_TARGET_TRIPLET=x64-windows-v143 `
  -DVCPKG_OVERLAY_TRIPLETS="$PWD/triplets"
```

构建 Release：

```powershell
cmake --build build --config Release
```

生成的 SKSE 插件文件名为：

```text
MHiYH.dll
```

运行日志写入 SKSE 日志目录：

```text
MHiYH.log
```

配置过程中，应确认以下两个阶段都使用：

```text
VC/Tools/MSVC/14.38.33130
```

需要检查的日志位置包括：

```text
Detecting compiler hash for triplet x64-windows-v143
Check for working CXX compiler
```

如果 vcpkg 依赖与本工程使用的 MSVC 小版本不同，不应继续链接，应删除 `build` 目录和相关错误缓存后重新配置。

## 工程结构

```text
MHiYH_SKSE_NG_Project/
├─ CMakeLists.txt
├─ CMakePresets.json
├─ README.md
├─ README_CN.md
├─ vcpkg.json
├─ vcpkg-configuration.json
├─ triplets/
│  └─ x64-windows-v143.cmake
├─ include/
│  ├─ PCH.h
│  └─ MMTYH/
│     ├─ Database.h
│     ├─ LinkedRefs.h
│     ├─ Papyrus.h
│     ├─ Plugin.h
│     ├─ Serialization.h
│     └─ Types.h
├─ src/
│  ├─ Database.cpp
│  ├─ LinkedRefs.cpp
│  ├─ Papyrus.cpp
│  ├─ Plugin.cpp
│  └─ Serialization.cpp
└─ Scripts/
   └─ Source/
      └─ MMTYHNative.psc
```

## 计划功能

- 为每名 Resident 动态启用或关闭 Sleep、Work、Guard Schedule；
- 根据游戏时间维护对应 Quest Alias；
- 使用 SkyUI MCM 配置每名 Resident 的 Schedule；
- Book of Homies / Resident Registry 管理界面；
- Guard Torch 行为；
- 从旧版 MHiYH 实现迁移数据；
- 为自定义随从框架提供更多兼容接口。

以上内容属于计划功能，不代表当前 `0.2.0` 源代码已经实现。

## Credits

- 原始概念：**My Home Is Your Home**，作者 Volek；
- Skyrim Special Edition 转换工作归功于 Allie1718，以及原 Mod 文档中列出的其他贡献者；
- 本仓库是独立的 SKSE/CommonLibSSE-NG 重构，不包含原插件的源代码。

开发过程中使用了 AI 工具辅助代码草拟、分析、调试与文档编写。最终架构决策、代码整合、修正、打包和游戏内验证由项目作者完成。
