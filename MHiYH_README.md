# MHiYH SKSE NG Project

Native SKSE/CommonLibSSE-NG backend for **My Home Is Your Home SKSE NG** for Skyrim Special Edition and Anniversary Edition.

The current source version is **0.6.4** and builds `MHiYH.dll`. This branch includes the optional Prisma UI schedule-manager integration described in [PRISMA_UI_PATCH_README.md](PRISMA_UI_PATCH_README.md).

> This repository contains the native DLL data layer, Papyrus sources and localized web assets under ui/. The companion `MHiYH.esl`, Quest records, AI Packages, compiled PEX files, and release package are maintained separately.

[中文说明](MHiYH_README_CN.md)

## Current features

- Native registry for up to **1,000 residents**, using stable slots `0–999`.
- Independent Home, Breakfast, Lunch, Dinner, Sleep, Work, and Guard markers for each resident.
- Per-resident Breakfast, Lunch, Dinner, Sleep, Work, and Guard schedules.
- Strict activity priority: Breakfast > Lunch > Dinner > Sleep > Work > Guard > Home.
- Dynamic game-time schedule evaluator.
- Runtime desired/applied Alias masks with change-only queues.
- Nearest-boundary scheduling for `RegisterForSingleUpdateGameTime`.
- Real-time clock-discontinuity detection for direct game-time changes.
- Native MCM APIs for atomic Apply and Restore Defaults operations.
- Prisma UI resident schedule manager with a first-grant favorited Lesser Power entry point.
- Case-insensitive resident keyword filtering.
- Runtime Actor-reference and resident-name caching for MCM enumeration.
- Runtime `ExtraLinkedRef` management for actor-specific package targets.
- SKSE co-save serialization with FormID remapping.
- Linked-reference and scheduler repair after loading a save.
- CommonLibSSE-NG runtime-independent build.

## Schedule defaults

| Activity | Start | End | Enabled by default | Radius |
|---|---:|---:|:---:|---:|
| Home | 00:00 | 24:00 | Yes | 1024 |
| Breakfast | 07:00 | 08:00 | No | 256 |
| Lunch | 12:00 | 13:00 | No | 256 |
| Dinner | 18:00 | 19:00 | No | 256 |
| Sleep | 22:00 | 07:00 | No | 256 |
| Work | 09:00 | 17:00 | No | 512 |
| Guard | 07:00 | 22:00 | No | 512 |

Home remains the permanent fallback. Every optional activity requires all of the following:

1. The corresponding marker exists.
2. The schedule is enabled.
3. The current game time is inside the configured interval.

Dialogue operations that set an activity marker call `SetScheduleEnabled(..., true)`. They preserve the configured start/end/radius values. The meal defaults are interpreted as 07:00–08:00, 12:00–13:00, and 18:00–19:00.

The matching No Breakfast/Lunch/Dinner/Sleep/Work/Guard operations disable the corresponding schedule before removing its marker and Alias state. The MCM displays enabled state as read-only and edits only times.

## Architecture

```text
ActorData / Schedule
        │
        ▼
C++ Schedule Evaluator
calculates desiredMask from RE::Calendar
        │
        ▼
compares desiredMask with runtime appliedMask
        │
        ▼
queues changed resident slots only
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

`RE::Calendar` is the current game-time source. Papyrus supplies the wake-up mechanism through one global `RegisterForSingleUpdateGameTime` registration. A low-frequency real-time poll detects direct `GameHour` changes, backward jumps, and other discontinuities.

## Resident enumeration and search

MCM enumeration uses:

```papyrus
Actor Function GetActorBySlot(Int aiSlot) Global Native
String Function GetResidentNameBySlot(Int aiSlot) Global Native
Int[] Function GetResidentPage(Int aiPage, String asNameFilter = "") Global Native
```

Update the DLL, MMTYHNative.pex and localized MCM scripts together. GetResidentPage returns the registered count, match count, clamped page index and up to ten resident slots. GetNextRegisteredSlot remains available for older scripts.

Each occupied `ActorData` slot stores the follower's UTF-8 full name. Registration and load-time recovery refresh that field from the live Actor when possible, while the MCM reads and filters the stored database value directly.

Search behavior is:

- Empty or whitespace-only input: show all registered residents.
- Non-empty input: case-insensitive substring match.
- Example: `luc` matches `Lucy`, `Lucia`, and `Lucky`.
- Results remain ordered by stable slot.
- The MCM displays ten matches per page and provides previous/next navigation.

## Marker kinds and activity masks

### Marker kinds

| Value | Kind |
|---:|---|
| `0` | Home |
| `1` | Sleep |
| `2` | Work |
| `3` | Guard |
| `4` | Breakfast |
| `5` | Lunch |
| `6` | Dinner |

### Activity masks

| Value | Activity |
|---:|---|
| `1` | Home |
| `2` | Sleep |
| `4` | Work |
| `8` | Guard |
| `16` | Breakfast |
| `32` | Lunch |
| `64` | Dinner |

## Native Papyrus API

The native script declaration is located at:

```text
Scripts/Source/MMTYHNative.psc
```

Main groups:

- Resident registry and slot enumeration
- Marker and linked-reference management
- Schedule read/write operations
- Atomic MCM Apply and Restore Defaults
- Dynamic schedule queue construction
- Desired/applied Alias mask commit/reject
- Next-boundary calculation
- Game-time discontinuity detection
- Database reset and package eligibility checks

## Serialization

Current identifiers:

```text
Unique ID:  MYHM
Record:     DATA
Version:    4
Name:       3
Schedule:   2
Legacy:     1
```

Versions 1, 2, and 3 remain readable. Version 4 adds the three meal markers and schedules. Migrated meal schedules use their disabled defaults. Version 1 migration also disables the legacy Sleep, Work, and Guard schedules. Very old records without a stored name require the resident to be registered again to populate the name field.

The following data is serialized:

- Actor reference and base FormIDs
- Stable resident slot
- Home, Breakfast, Lunch, Dinner, Sleep, Work, and Guard marker data
- Cell and worldspace FormIDs
- Marker position and rotation
- Schedule configuration
- Resident UTF-8 full name

Runtime Actor pointers, applied Alias masks, and timer baselines are not serialized. They are rebuilt after loading.

## Build requirements

- Windows 10 or later
- Visual Studio 2022
- MSVC v143 toolset `14.38.33130`
- CMake 3.24 or later
- vcpkg
- CommonLibSSE-NG
- C++23

## Build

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

The output is `MHiYH.dll`. Runtime diagnostics are written to `MHiYH.log`.

## Changelog

### 0.5.0

- Added the Prisma UI API v2 bridge and original resident schedule interface.
- Added the `MHiYHPrismaUI.esl` Lesser Power entry point, granted and favorited on first installation.
- Reused the existing database, scheduler, Papyrus refresh function, serialization, and MCM fallback.
- Added reproducible ESL generation and runtime archive packaging tools.


### 0.4.0

- Added Breakfast, Lunch, and Dinner marker/schedule records with defaults 07:00–08:00, 12:00–13:00, and 18:00–19:00.
- Enforced one active package with priority Breakfast > Lunch > Dinner > Sleep > Work > Guard > Home.
- Expanded serialization to version 4 with version 1/2/3 migration.
- Expanded linked-reference repair, Papyrus Alias scheduling, and MCM time editing to all seven activities.
- Kept all Enabled controls read-only in MCM; dialogue options own marker placement and package activation.
- Added controller support for three meal quests/keywords and a transactional Move Home operation.
- Added an SSEEdit builder script for the new ESL keywords, Eat packages, quests, dialogue topics, INFO fragments, and Area child links.

### 0.3.5

- Added a fixed-size UTF-8 `fullName` field to `ActorData`; registering a resident now writes the follower's full display name into the native database record.
- Upgraded serialization to version 3 while retaining version 1/2 co-save migration; legacy entries populate their names whenever the Actor can be resolved.
- Resident names and filtering in the MCM now read directly from the native database instead of deriving names through Home Quest aliases.
- Replaced the confusing SkyUI `AddMenuOption` popup with a directly clickable resident list in the right MCM column.
- Updated the project and MCM script versions to 0.3.5 / 5.
- Rebuild `MHiYH.dll` and recompile `MHiYHMCM.pex`. No ESL change is required.

### 0.3.4

- Fixed Resident menu names by resolving each registered slot through the Home Quest `ResidentXXX` alias first, then reading the Actor display name in Papyrus.
- The Home Quest aliases are now the authoritative MCM Actor/name bridge, avoiding dependence on native Actor/String return-value marshalling for normal Resident selection.
- Added ActorBase name fallback and retained the native resident-name cache only as a final compatibility fallback.
- Resident selection now resolves the selected Actor through the same Home Quest alias path, so Sleep, Work, and Guard controls become editable for the chosen follower.
- Removed per-entry `Debug.Trace` calls from Resident-menu construction because some logging overlays can surface those traces over the MCM.
- Confirmed that the Resident selector uses SkyUI's standard `AddMenuOption` / `SetMenuDialogOptions` control. The popup displays one highlighted item at a time; use Up/Down and Enter to select.
- Fixed version drift: the runtime `MHiYH.log` version is now generated from the CMake project version instead of a separately hard-coded value in `Plugin.h`.
- Updated the project and MCM script versions to 0.3.4 / 4.
- Rebuild `MHiYH.dll` and recompile `MHiYHMCM.pex`. No ESL change is required.

### 0.3.3

- Attempted to improve native resident-name marshalling by returning `std::string` from `GetResidentNameBySlot`.
- Removed the previous `RE::BSFixedString` return path, which could appear as `None` to Papyrus while DLL-side filtering and logging still had the correct name.
- Added fallback handling for the state where the MCM reported matching resident slots but received an empty native name.
- The MCM now treats empty or `None` resident names as invalid and falls back to `Resident <slot>`.
- The Resident drop-down is built from a fresh local string array whenever it opens, avoiding stale save-bound menu arrays.
- Added Papyrus diagnostics for every matched resident and every string passed to SkyUI.
- Increased the MCM script version to 3 so existing saves discard stale resident menu arrays.
- Updated project metadata from 0.3.2 to 0.3.3.
- `MHiYH.dll` and `MHiYHMCM.pex` must be rebuilt. `MMTYHNative.pex` does not require recompilation because the Papyrus declaration is unchanged.

### 0.3.2


- Exposed the native `GetResidentNameBySlot` function to Papyrus.
- Changed the MCM resident list to use the same DLL-side resident name source as keyword filtering.
- Removed the requirement that `GetActorBySlot` must resolve before a registered slot can appear in the Resident menu.
- Rebuilds the resident list again when the Resident drop-down opens, so accepted search text and newly registered residents cannot be hidden by a delayed SkyUI page refresh.
- Added MCM diagnostics for accepted search text and the number of matching resident slots.
- Incremented the MCM script version and resets stale resident-selection buffers when upgrading an existing save.
- English-name filtering remains trimmed, case-insensitive substring matching; non-ASCII names continue to use UTF-8 substring matching.
- `MMTYHNative.pex` and `MHiYHMCM.pex` must be recompiled because the Native declaration and MCM script changed.
- Updated project metadata from 0.3.1 to 0.3.2.

### 0.3.1

- Fixed MCM resident enumeration after Set Home by caching the live Actor reference received by `RegisterActor`.
- Added a runtime resident display-name cache.
- Added robust Actor resolution fallback from the stored reference FormID.
- Changed resident filtering to trimmed, case-insensitive substring matching.
- Empty or whitespace-only searches now enumerate all registered residents.
- Added native diagnostics for registration, first enumeration result, Actor resolution failures, and schedule enable changes.
- Confirmed that dialogue Set Sleep, Set Work, and Set Guard operations preserve their configured hours/radii and set the relevant schedule to `enabled=true`.
- Synchronized `Scripts/Source/MMTYHNative.psc` with all native functions implemented by the 0.3.x DLL.
- Updated project metadata from 0.3.0 to 0.3.1.

### 0.3.0

- Added the dynamic Schedule Evaluator.
- Added desired/applied Alias masks and change-only resident queues.
- Added next game-time boundary calculation.
- Added real-time game-time discontinuity detection.
- Added MCM schedule APIs:
  - `SetActivitySchedules`
  - `ResetActivitySchedules`
  - schedule getters and enable setters
- Changed optional schedule defaults to disabled.
- Upgraded serialization from version 1 to version 2 with legacy migration.
- Added runtime schedule invalidation and load-time recovery.

### 0.2.0

- Added the 1,000-resident native registry.
- Added stable slots and four independent marker records.
- Added linked-reference management.
- Added SKSE co-save persistence and FormID remapping.

## Credits

- Original concept: **My Home Is Your Home** by Volek.
- Skyrim Special Edition conversion work is credited to Allie1718 and the contributors named by the original mod documentation.
- This repository is an independent SKSE/CommonLibSSE-NG rebuild.

AI tools have been used for drafting, analysis, debugging, and documentation. Final architecture decisions, integration, packaging, and in-game verification are performed by the project author.
