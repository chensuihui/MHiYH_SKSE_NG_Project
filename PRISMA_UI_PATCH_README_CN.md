# MHiYH Prisma UI 日程管理补丁

这是 **My Home Is Your Home SKSE NG** 的 Prisma UI 日程管理补丁源代码与运行时资源原型。

主包提供 MHiYH.dll。可选界面与主包按以下方式配合。

- `MHiYHPrismaUI.esl`：提供一个 Lesser Power 作为 UI 入口；
- `PrismaUI/views/MHiYH/`：HTML、CSS 与 JavaScript 界面；
- DLL 内的 Prisma UI JSON Bridge、Power 监听和原生日程写入逻辑。

![界面预览](docs/ui-preview.png)

## 设计结论

### 为什么共用 `MHiYH.dll`

Resident 数据库、稳定 Slot、Marker、Schedule 和 Scheduler 全部由基础 Mod 的 `MHiYH.dll` 持有。若补丁另建独立 DLL，就只能重复维护数据库或再设计一套跨 DLL ABI，复杂度和兼容风险都更高。

因此本补丁直接在现有工程中集成 Prisma UI：

```text
Lesser Power
    │ TESSpellCastEvent
    ▼
MHiYH.dll / PrismaUIManager
    │ CreateView + JSON Interop
    ▼
PrismaUI/views/MHiYH/index.html
    │ Apply / Restore
    ▼
Database::SetActivitySchedules / ResetActivitySchedules
    │
    ├─ Scheduler::MarkDirty
    ├─ MHiYHController.RequestScheduleRefresh(False)
    └─ Actor.EvaluatePackage()
```

### 为什么入口是 Lesser Power，而不是 `SHOU` 记录

它在游戏中位于 Powers/吼声槽，可加入 Favorites，并使用 Power/Shout 键触发，但不需要龙语、Word of Power 或冷却机制。这也适合纯 UI 入口。

首次进入新游戏或首次读取安装补丁后的存档时，DLL 会：

1. 向玩家授予 `MHiYH: Resident Schedules`；
2. 将它加入 Favorites；
3. 后续尊重玩家手动取消收藏的选择，不会每次读档强制收藏。

## UI 行为

- 左侧显示全部已登记 Resident，支持按名称或稳定 Slot 搜索；
- 右侧编辑 Breakfast、Lunch、Dinner、Sleep、Work 和 Guard 时间；
- 支持跨午夜时间，例如 Sleep `22:00 → 07:00`；
- 开始和结束时间不能相同；
- 普通行为的地点和 Enabled 状态仍由 NPC 对话管理，UI 只读显示；
- 已配置 Guard 地点时，可切换 Passive Guard / Active Guard；
- Restore Defaults 保留原有 Enabled 状态与 Guard 模式；
- Apply 后复用原有 Scheduler、Alias 队列与 Package 刷新链路；
- `Escape` 或右上角关闭按钮退出界面；
- 打开界面时暂停游戏。

原 SkyUI MCM 页面没有删除，可作为兼容后备。

## 依赖与兼容边界

运行依赖：

- My Home Is Your Home SKSE NG；
- SKSE；
- Address Library / 基础 Mod 原有运行依赖；
- Prisma UI，使用上传的 API Header 1.4.0 / API v2；
- `MHiYHPrismaUI.esl` 必须在 `MHiYH.esl` 之后加载。

此补丁：

- 不修改 `MHiYH.esl`；
- 不修改或重编译现有 Papyrus 脚本；
- 不改变 SKSE co-save 格式；
- 不复制 Horde 的 HTML、CSS、字体、图标或美术设计；
- 仅借鉴其“Power/ESP 入口 + SKSE DLL + Prisma UI View”的通用集成模式。

## 文件结构

```text
include/PrismaUI_API.h                 Prisma UI 官方 Modder API Header
include/MMTYH/PrismaUI.h               UI Manager 声明
src/PrismaUI.cpp                       C++/JS Bridge、Power 监听、日程写入
src/Plugin.cpp                         SKSE 生命周期接入
MHiYHPrismaUI.esl（单独维护）              UI Lesser Power
ui/{en,zh-CN}/PrismaUI/views/MHiYH/           UI 页面
runtime/SKSE/Plugins/MHiYH.dll          构建后自动暂存到此处
```

## Windows 构建

要求与基础工程一致，并新增 `nlohmann-json` 依赖：

- Windows 10/11；
- Visual Studio 2022；
- MSVC v143 Toolset `14.38.33130`；
- CMake 3.24+；
- vcpkg；
- CommonLibSSE-NG；
- C++23。

在项目根目录运行：

```powershell
Remove-Item -Recurse -Force .\build -ErrorAction SilentlyContinue

cmake -S . -B build `
  -G "Visual Studio 17 2022" `
  -A x64 `
  -T "v143,version=14.38.33130" `
  -DCMAKE_TOOLCHAIN_FILE=C:/dev/vcpkg/scripts/buildsystems/vcpkg.cmake `
  -DVCPKG_TARGET_TRIPLET=x64-windows-v143 `
  -DVCPKG_OVERLAY_TRIPLETS="$PWD/triplets"

cmake --build build --config Release
```

成功后，CMake 会把新 DLL 自动复制到：

```text
runtime/SKSE/Plugins/MHiYH.dll
```

打包时，主包提供 DLL。界面补丁使用单独维护的 MHiYHPrismaUI.esl，并从 ui/en 或 ui/zh-CN 复制 PrismaUI 目录。

## 安装与测试

1. 安装基础 My Home Is Your Home SKSE NG；
2. 安装 Prisma UI；
3. 安装界面补丁，保留主包 DLL；
4. 启用 `MHiYHPrismaUI.esl`，确保它位于 `MHiYH.esl` 之后；
5. 读取存档；
6. 在 Favorites 中装备 `MHiYH: Resident Schedules`；
7. 使用 Power/Shout 键打开界面；
8. 修改时间并 Apply；
9. 等待或修改游戏时间，确认对应 Package 正确切换；
10. 检查 `Documents/My Games/Skyrim Special Edition/SKSE/MHiYH.log`。

建议覆盖测试：

- Resident 数量为 0、1、1000；
- 英文、中文及特殊字符名称；
- 搜索和切换 Resident；
- 六项开始/结束时间；
- 跨午夜区间；
- 无 Guard 地点、有 Passive Guard、有 Active Guard；
- Apply、Restore Defaults、Escape 关闭；
- 新游戏、旧存档首次安装、卸载补丁后使用原有 MCM；
- Skyrim 1.5.97 与目标 AE 运行时。

## 当前验证状态

发布前请在游戏中验证 Power、Favorites、界面和日程切换，并使用 SSEEdit 检查 ESL。

## 故障排查

### Power 存在但使用后没有界面

检查：

- `Data/SKSE/Plugins/PrismaUI.dll`；
- `Data/PrismaUI/views/MHiYH/index.html`；
- 主包的 MHiYH.dll 是否生效；
- `MHiYH.log` 中是否出现 `PrismaUI schedule view initialized`。

### 日志显示 API v2 unavailable

安装与本工程 Header 匹配的 Prisma UI 版本。补丁仍会授予 Power，但使用时只会显示依赖错误通知。

### UI 保存成功但 NPC 没有立刻切换

确认 NPC 已通过对话配置对应地点，并且已被解雇；基础 Mod 的 follower package 优先级仍高于 home schedule package。随后检查 Scheduler/Alias 相关日志。
