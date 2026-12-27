# MHiYH SKSE NG Project

这是 **My Home Is Your Home SKSE NG** 的原生 SKSE/CommonLibSSE-NG 后端工程，适用于 Skyrim Special Edition 与 Anniversary Edition。

当前源代码版本为 **0.6.4**，构建产物为 `MHiYH.dll`。此分支包含可选 Prisma UI 日程管理集成，详见 [PRISMA_UI_PATCH_README_CN.md](PRISMA_UI_PATCH_README_CN.md)。

> 本仓库包含 DLL 原生数据层与 Papyrus 脚本源码及 ui/ 下的中英文界面。配套的 `MHiYH.esl`、Quest、AI Package、已编译 PEX 和发布安装包由其他流程维护。

[English README](MHiYH_README.md)

## 当前功能

- 最多登记 **1,000 名 Resident**，使用稳定的 `0–999` Slot。
- 每名 Resident 分别保存 Home、Breakfast、Lunch、Dinner、Sleep、Work、Guard Marker。
- 每名 Resident 独立保存 Breakfast、Lunch、Dinner、Sleep、Work、Guard Schedule。
- 严格按 Breakfast > Lunch > Dinner > Sleep > Work > Guard > Home 选择唯一活动。
- 根据游戏时间动态计算 Schedule。
- 使用 `desiredMask` 与运行时 `appliedMask` 进行状态收敛。
- 只把状态发生变化的 Resident Slot 加入队列。
- 计算最近 Schedule 边界，供 `RegisterForSingleUpdateGameTime` 使用。
- 使用现实时间低频检查直接修改游戏时间等异常跳变。
- 提供 MCM 原子 Apply 与 Restore Defaults Native API。
- 提供 Prisma UI Resident 日程界面，并通过首次授予时自动收藏的 Lesser Power 唤出。
- Resident 名称支持不区分大小写的关键字搜索。
- 为 MCM Resident 枚举维护运行时 Actor 引用与显示名称缓存。
- 使用运行时 `ExtraLinkedRef` 为共享 Package 提供 Actor 独立目标。
- 使用 SKSE co-save 保存数据库并执行 FormID 重映射。
- 读档后修复 Linked Reference 与 Scheduler 运行时状态。
- 基于 CommonLibSSE-NG 构建。

## Schedule 默认值

| 行为 | 开始时间 | 结束时间 | 默认启用 | Radius |
|---|---:|---:|:---:|---:|
| Home | 00:00 | 24:00 | 是 | 1024 |
| Breakfast | 07:00 | 08:00 | 否 | 256 |
| Lunch | 12:00 | 13:00 | 否 | 256 |
| Dinner | 18:00 | 19:00 | 否 | 256 |
| Sleep | 22:00 | 07:00 | 否 | 256 |
| Work | 09:00 | 17:00 | 否 | 512 |
| Guard | 07:00 | 22:00 | 否 | 512 |

Home 始终作为最低优先级 fallback。每个可选行为都必须同时满足：

1. 已设置对应 Marker；
2. 对应 Schedule 已启用；
3. 当前游戏时间位于开始和结束时间范围内。

设置行为地点的对话会调用 `SetScheduleEnabled(..., true)`，因此会保留 MCM 中配置的时间与 Radius。三餐默认时间按 07:00–08:00、12:00–13:00、18:00–19:00 解释。

对应的 No Breakfast/Lunch/Dinner/Sleep/Work/Guard 会先禁用 Schedule，再清除 Marker 与 Alias。MCM 中 Enabled 仅作只读预览，MCM 只修改时间。

## 架构

```text
ActorData / Schedule
        │
        ▼
C++ Schedule Evaluator
通过 RE::Calendar 计算 desiredMask
        │
        ▼
与运行时 appliedMask 对比
        │
        ▼
只生成状态变化的 Resident Slot 队列
        │
        ▼
Papyrus Schedule Manager
        │
        ├─ HomeQuest Alias
        ├─ BreakfastQuest Alias
        ├─ LunchQuest Alias
        ├─ DinnerQuest Alias
        ├─ SleepQuest Alias
        ├─ WorkQuest Alias
        └─ GuardQuest Alias
        │
        ▼
Actor.EvaluatePackage()
        │
        ▼
CommitAppliedAliasMask()
```

`RE::Calendar` 是当前游戏时间的数据来源。Papyrus 使用一个全局 `RegisterForSingleUpdateGameTime` 作为唤醒机制。低频现实时间 Poll 用于发现直接修改 `GameHour`、时间倒退和明显时间跳跃。

## Resident 枚举与搜索

MCM 使用以下接口：

```papyrus
Actor Function GetActorBySlot(Int aiSlot) Global Native
String Function GetResidentNameBySlot(Int aiSlot) Global Native
Int[] Function GetResidentPage(Int aiPage, String asNameFilter = "") Global Native
```

主包 DLL、MMTYHNative.pex 和中英文 MCM 脚本需要配套更新。GetResidentPage 一次返回登记总数、匹配总数、修正后的页码和最多十个居民槽位。旧接口 GetNextRegisteredSlot 继续可用。

每个已使用的 `ActorData` Slot 都会保存 follower 的 UTF-8 full name。Papyrus 在登记时读取 ActorBase 名称并传入 DLL，MCM 的展示和搜索直接读取持久化数据库名称。

搜索规则：

- 输入为空或只有空格：显示所有已登记 Resident；
- 输入非空：不区分英文字母大小写的子字符串匹配；
- 例如 `luc` 可以匹配 `Lucy`、`Lucia` 和 `Lucky`；
- 结果按稳定 Slot 顺序排列；
- MCM 每页显示 10 个匹配结果，并提供上一页/下一页导航。

## Marker 类型与 Activity Mask

### Marker 类型

| 数值 | 类型 |
|---:|---|
| `0` | Home |
| `1` | Sleep |
| `2` | Work |
| `3` | Guard |
| `4` | Breakfast |
| `5` | Lunch |
| `6` | Dinner |

### Activity Mask

| 数值 | 行为 |
|---:|---|
| `1` | Home |
| `2` | Sleep |
| `4` | Work |
| `8` | Guard |
| `16` | Breakfast |
| `32` | Lunch |
| `64` | Dinner |

## Papyrus Native API

声明文件：

```text
Scripts/Source/MMTYHNative.psc
```

主要接口分组：

- Resident 登记、注销、Slot 查询与枚举；
- Marker 与 Linked Reference 管理；
- Schedule 读取和写入；
- MCM 原子 Apply 与 Restore Defaults；
- 动态 Schedule 变化队列；
- desired/applied Alias Mask 提交与失败重试；
- 最近时间边界计算；
- 游戏时间异常跳变检测；
- 数据库重置和 Package 执行资格检查。

## 序列化

当前标识：

```text
Unique ID:  MYHM
Record:     DATA
Version:    4
Name:       3
Schedule:   2
Legacy:     1
```

版本 1、2、3 的 co-save 均可读取。版本 4 新增三餐 Marker 和 Schedule；迁移后它们保持默认禁用。版本 1 还会禁用旧 Sleep、Work、Guard。没有保存名称的早期记录需要重新执行一次 Set Home 才能补写名称。

序列化内容：

- Actor Reference 与 Actor Base FormID；
- 稳定 Resident Slot；
- Home、Breakfast、Lunch、Dinner、Sleep、Work、Guard Marker；
- Cell 与 Worldspace FormID；
- Marker 坐标与旋转；
- Schedule 配置；
- Resident UTF-8 full name。

以下运行时数据不会写入 co-save，而是在读档后重建：

- Actor 指针缓存；
- applied Alias Mask；
- 时间检测基线。

## 构建要求

- Windows 10 或更高版本；
- Visual Studio 2022；
- MSVC v143 Toolset `14.38.33130`；
- CMake 3.24 或更高版本；
- vcpkg；
- CommonLibSSE-NG；
- C++23。

## 构建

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

输出文件为 `MHiYH.dll`，运行日志为 `MHiYH.log`。

## 更新日志

### 0.5.0

- 新增 Prisma UI API v2 Bridge 与原创 Resident 日程管理界面。
- 新增 `MHiYHPrismaUI.esl` Lesser Power 入口，首次安装时自动授予并收藏。
- 复用现有数据库、Scheduler、Papyrus 刷新函数、序列化格式与 MCM 后备页面。
- 新增可重复生成 ESL 和打包运行时安装包的工具。


### 0.4.0

- 新增 Breakfast、Lunch、Dinner Marker/Schedule，默认时间分别为 07:00–08:00、12:00–13:00、18:00–19:00。
- 严格保证只激活一个 Package，优先级为 Breakfast > Lunch > Dinner > Sleep > Work > Guard > Home。
- 序列化升级为版本 4，并兼容迁移版本 1/2/3。
- Linked Reference 修复、Papyrus Alias 调度和 MCM 时间编辑扩展到全部七种行为。
- MCM 中所有 Enabled 控件继续保持只读；地点写入和 Package 启停由对话负责。
- Controller 新增三餐 Quest/Keyword 以及事务式 Move Home。
- 新增 SSEEdit 构建脚本，用于创建 ESL 中的 Keyword、Eat Package、Quest、Dialogue、INFO Fragment 与 Area 子选项链接。

### 0.3.5

- 在 `ActorData` 中新增固定长度 UTF-8 `fullName` 字段，Resident 登记时直接把 follower full name 写入原生数据库。
- 序列化版本升级为 3，并兼容读取版本 1/2 co-save；旧条目会在 Actor 可解析时自动补写名称。
- MCM Resident 名称和搜索均直接读取原生数据库，不再通过 Home Quest Alias 动态推导名称。
- 移除容易误解为“预设/退出”弹窗的 `AddMenuOption` 下拉控件，改为右栏可直接单击选择的 Resident 列表。
- 工程版本更新为 0.3.5，MCM 脚本版本更新为 5。
- 必须重新构建 `MHiYH.dll` 并重新编译 `MHiYHMCM.pex`；不需要修改 ESL。

### 0.3.4

- 修复 Resident 菜单名称：MCM 现在优先通过 Home Quest 的 `ResidentXXX` Alias 解析每个稳定 Slot，并在 Papyrus 中读取 Actor 的显示名称。
- Home Quest Alias 现在是 MCM 获取 Actor 与名称的权威桥接路径，正常 Resident 选择不再依赖 Native Actor/String 返回值封送。
- 增加 ActorBase 名称回退；DLL Resident 名称缓存仅保留为最终兼容回退。
- 选择 Resident 时也通过同一 Home Quest Alias 获取 Actor，使对应 Sleep、Work、Guard 控件可以正常编辑。
- 移除构造 Resident 菜单时逐项执行的 `Debug.Trace`，避免某些日志显示 Mod 把调试文本覆盖到 MCM 界面上。
- 确认 Resident 选择器使用 SkyUI 标准的 `AddMenuOption` / `SetMenuDialogOptions` 控件。弹窗一次显示当前高亮项，通过方向键上下切换，按 Enter 接受。
- 修复版本漂移：`MHiYH.log` 的运行时版本现在直接来自 CMake 工程版本，不再由 `Plugin.h` 单独硬编码。
- 工程版本更新为 0.3.4，MCM 脚本版本更新为 4。
- 必须重新构建 `MHiYH.dll` 并重新编译 `MHiYHMCM.pex`；不需要修改 ESL。

### 0.3.3

- 尝试通过把 `GetResidentNameBySlot` 返回类型改为 `std::string` 改善 Native 字符串封送。
- 移除原来的 `RE::BSFixedString` 返回路径；该路径可能导致 DLL 内部搜索和日志已有正确名称，但 Papyrus 收到 `None`。
- 为 MCM 已显示匹配数量但 Native 名称为空的情况增加回退显示。
- MCM 现在会把空名称或 `None` 名称视为无效，并回退显示为 `Resident <slot>`。
- 每次打开 Resident 下拉菜单时都会构造新的局部字符串数组，避免旧存档中的持久数组残留 `None`。
- 新增每个匹配 Resident 和每个传给 SkyUI 的菜单字符串调试日志。
- MCM 脚本版本提升到 3，旧存档升级时会清除过时的 Resident 菜单数组。
- 工程版本从 0.3.2 更新为 0.3.3。
- 必须重新构建 `MHiYH.dll` 并重新编译 `MHiYHMCM.pex`。Papyrus Native 声明没有变化，因此 `MMTYHNative.pex` 不需要重新编译。

### 0.3.2


- 将 DLL 已实现的 `GetResidentNameBySlot` 公开为 Papyrus Native 接口。
- MCM Resident 列表改为使用与 DLL 关键字过滤完全相同的 Resident 名称来源。
- Resident Slot 不再因为 `GetActorBySlot` 暂时无法解析 Actor 而被直接从下拉菜单中丢弃。
- 打开 Resident 下拉菜单时会再次查询 DLL，避免 SkyUI 页面刷新延迟导致新搜索词或新登记 Resident 没有进入菜单。
- 新增 MCM 调试日志，记录已接受的搜索文本和匹配到的 Resident 数量。
- 提升 MCM 脚本版本，并在旧存档升级时清除过时的搜索、选择和数组缓存。
- 英文名称继续使用去除首尾空格、不区分大小写的关键字包含匹配；非 ASCII 名称使用 UTF-8 子字符串匹配。
- 由于 Native 声明和 MCM 脚本发生变化，必须重新编译 `MMTYHNative.pex` 与 `MHiYHMCM.pex`。
- 工程版本从 0.3.1 更新为 0.3.2。

### 0.3.1

- 修复 Set Home 后 MCM 能检测到数据库数量，但 Resident 下拉菜单为空的问题。
- `RegisterActor` 现在会缓存调用时收到的实时 Actor 引用。
- 新增每个 Slot 的运行时 Resident 显示名称缓存。
- 增强通过 Actor Reference FormID 恢复 Actor 的逻辑。
- Resident 搜索改为去除首尾空格、不区分大小写的关键字包含匹配。
- 空字符串或纯空格搜索会返回所有已登记 Resident。
- 新增登记 Resident、首次枚举结果、Actor 解析失败和 Schedule Enabled 改动日志。
- 确认 Set Sleep、Set Work、Set Guard 对话会保留默认时间和 Radius，并把对应 Schedule 写为 `enabled=true`。
- 将 `Scripts/Source/MMTYHNative.psc` 同步到 0.3.x DLL 已实现的完整 Native API。
- 工程版本从 0.3.0 更新为 0.3.1。

### 0.3.0

- 实现动态 Schedule Evaluator。
- 实现 desired/applied Alias Mask 与变化 Slot 队列。
- 实现最近游戏时间边界计算。
- 实现现实时间低频游戏时间异常检测。
- 新增 MCM Schedule API：
  - `SetActivitySchedules`
  - `ResetActivitySchedules`
  - Schedule Getter 与 Enabled Setter
- Sleep、Work、Guard 默认状态改为禁用。
- 序列化版本升级为 2，并支持版本 1 迁移。
- 增加读档后的 Schedule 失效与重建流程。

### 0.2.0

- 实现最多 1,000 名 Resident 的原生数据库。
- 实现稳定 Slot 与四类独立 Marker 数据。
- 实现运行时 Linked Reference 管理。
- 实现 SKSE co-save 与 FormID 重映射。

## Credits

- 原始概念：**My Home Is Your Home**，作者 Volek；
- Skyrim Special Edition 转换工作归功于 Allie1718，以及原 Mod 文档中列出的其他贡献者；
- 本仓库为独立 SKSE/CommonLibSSE-NG 重构。

开发过程中使用 AI 工具辅助代码草拟、分析、调试与文档编写。最终架构决策、代码整合、打包和游戏内验证由项目作者完成。
