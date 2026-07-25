# MHiYH SKSE NG Project

Native SKSE/CommonLibSSE-NG backend for an independent rebuild of **My Home Is Your Home** for Skyrim Special Edition and Anniversary Edition.

This repository contains the C++ DLL data layer and Papyrus native declarations used by the mod. The current source version is **0.2.0** and builds `MHiYH.dll`.

> This repository is not the complete playable mod package. The companion `MHiYH.esl`, quests, packages, dialogue records, compiled Papyrus scripts, and distribution files are built and packaged separately.

[中文说明](README_CN.md)

## Current features

- Fixed-capacity native registry for up to **1,000 residents**.
- Stable resident slots from `0` to `999`.
- Independent marker data for:
  - Home
  - Sleep
  - Work
  - Guard
- Per-resident schedule data reserved for Home, Sleep, Work, and Guard.
- Native Papyrus API for resident registration, marker management, schedule storage, and state queries.
- Runtime `ExtraLinkedRef` management so shared ESL packages can resolve a different target marker for each actor.
- SKSE co-save serialization with FormID remapping.
- Linked-reference repair after loading a save.
- Runtime-version-independent build through CommonLibSSE-NG.

## Current schedule status

The current `0.2.0` code stores schedule configuration in the native database, but it does **not yet dynamically activate or clear Quest Aliases according to game time**.

Default schedule data currently stored for each resident:

| Activity | Start | End | Enabled | Radius |
|---|---:|---:|:---:|---:|
| Home | 00:00 | 24:00 | Yes | 1024 |
| Sleep | 22:00 | 07:00 | Yes | 256 |
| Work | 09:00 | 17:00 | Yes | 512 |
| Guard | 07:00 | 22:00 | Yes | 512 |

Dynamic schedule evaluation and MCM configuration are planned separately.

## Architecture

The DLL is responsible for persistent native data and runtime linked references. The ESL and Papyrus controller remain responsible for creating markers and managing Quest Aliases.

```text
Papyrus / ESL Controller
        │
        ├─ creates runtime XMarkers
        ├─ registers residents
        ├─ fills the matching Quest Aliases
        └─ calls Actor.EvaluatePackage()
        │
        ▼
MMTYHNative Papyrus API
        │
        ├─ native resident database
        ├─ marker and schedule storage
        ├─ ExtraLinkedRef management
        └─ SKSE co-save serialization
        │
        ▼
Shared ESL AI Packages
resolve actor-specific Home / Sleep / Work / Guard markers
```

The DLL intentionally does not modify an ActorBase package array or runtime Alias Package Data.

## Marker kinds

The native API uses the following integer values:

| Value | Marker kind |
|---:|---|
| `0` | Home |
| `1` | Sleep |
| `2` | Work |
| `3` | Guard |

The ESL keywords currently expected by `LinkedRefs.cpp` are loaded from `MHiYH.esl`:

| Local FormID | Purpose |
|---:|---|
| `0x801` | Home marker link |
| `0x802` | Sleep marker link |
| `0x803` | Work marker link |
| `0x804` | Guard marker link |

## Papyrus native API

The native script class is:

```text
MMTYHNative
```

Its source declaration is located at:

```text
Scripts/Source/MMTYHNative.psc
```

### Resident registry

```papyrus
Int Function RegisterActor(Actor akActor) Global Native
Bool Function UnregisterActor(Actor akActor) Global Native
Bool Function IsRegistered(Actor akActor) Global Native
Int Function GetSlot(Actor akActor) Global Native
Int Function GetRegisteredCount() Global Native
```

### Marker management

```papyrus
Bool Function SetMarker(Actor akActor, Int aiKind, ObjectReference akMarker) Global Native
Bool Function SetMarkerLink(Actor akActor, Int aiKind, ObjectReference akMarker, Keyword akKeyword) Global Native
Bool Function ClearMarker(Actor akActor, Int aiKind) Global Native
Bool Function ClearMarkerLink(Actor akActor, Int aiKind, Keyword akKeyword) Global Native
ObjectReference Function GetMarker(Actor akActor, Int aiKind) Global Native
Bool Function HasMarker(Actor akActor, Int aiKind) Global Native
```

`SetMarkerLink()` updates the native database and the actor's runtime linked reference as one operation. If the linked-reference update fails, the database marker change is rolled back.

### Schedule storage

```papyrus
Bool Function SetSchedule(Actor akActor, Int aiKind, Int aiStartHour, Int aiEndHour, Bool abEnabled, Float afRadius) Global Native
Int Function GetScheduleStart(Actor akActor, Int aiKind) Global Native
Int Function GetScheduleEnd(Actor akActor, Int aiKind) Global Native
Bool Function IsScheduleEnabled(Actor akActor, Int aiKind) Global Native
Float Function GetScheduleRadius(Actor akActor, Int aiKind) Global Native
```

Valid schedule input currently requires:

- Start hour: `0`–`23`
- End hour: `0`–`24`
- Start and end must differ
- Radius must be finite and non-negative

### Other functions

```papyrus
Bool Function AreHomePackagesAllowed(Actor akActor) Global Native
Function ResetDatabase() Global Native
```

`AreHomePackagesAllowed()` currently returns true only when the actor is registered and is not a current player teammate.

## Serialization

The plugin stores registered residents in the SKSE co-save.

Current serialization identifiers:

```text
Unique ID:  MYHM
Record:     DATA
Version:    1
```

Saved data includes:

- Actor reference and base FormIDs
- Stable slot number
- Home, Sleep, Work, and Guard marker data
- Cell and worldspace FormIDs
- Marker position and rotation
- Schedule configuration

On load, saved FormIDs are resolved through the SKSE serialization interface. Invalid or missing actor references are discarded. Runtime linked references are repaired after `kPostLoadGame`.

## Requirements

- Windows 10 or later
- Visual Studio 2022
- MSVC v143 toolset `14.38.33130`
- CMake 3.24 or later
- vcpkg
- CommonLibSSE-NG
- C++23 compiler support

The repository contains:

- `vcpkg.json`
- `vcpkg-configuration.json`
- `triplets/x64-windows-v143.cmake`

The custom triplet pins the project and static dependencies to MSVC `14.38.33130` to avoid STL ABI mismatches such as unresolved `__std_search_1` symbols.

## Build

Open PowerShell in the repository root.

Remove any build directory previously configured with another compiler version:

```powershell
Remove-Item -Recurse -Force .\build -ErrorAction SilentlyContinue
```

Configure the project, replacing the vcpkg path when necessary:

```powershell
cmake -S . -B build `
  -G "Visual Studio 17 2022" `
  -A x64 `
  -T "v143,version=14.38.33130" `
  -DCMAKE_TOOLCHAIN_FILE=C:/dev/vcpkg/scripts/buildsystems/vcpkg.cmake `
  -DVCPKG_TARGET_TRIPLET=x64-windows-v143 `
  -DVCPKG_OVERLAY_TRIPLETS="$PWD/triplets"
```

Build the Release configuration:

```powershell
cmake --build build --config Release
```

The resulting plugin is produced in the Release output directory as:

```text
MHiYH.dll
```

The runtime log is written to the SKSE log directory as:

```text
MHiYH.log
```

During configuration, verify that both the vcpkg compiler detection and the CMake C++ compiler check use:

```text
VC/Tools/MSVC/14.38.33130
```

Do not continue to the linking stage when the compiler versions differ.

## Project structure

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

## Planned work

- Dynamic per-resident Sleep, Work, and Guard schedule activation.
- SkyUI MCM schedule configuration.
- Book of Homies / resident registry interface.
- Guard Torch behavior.
- Migration support from older MHiYH implementations.
- Additional compatibility hooks for custom follower frameworks.

## Credits

- Original concept: **My Home Is Your Home** by Volek.
- Skyrim Special Edition conversion work credited to Allie1718 and the contributors listed by the original mod documentation.
- This repository is an independent SKSE/CommonLibSSE-NG rebuild and does not contain the original plugin's source code.

Development has been assisted by AI tools for code drafting, analysis, debugging, and documentation. Final architecture decisions, integration, packaging, and in-game verification are performed by the project author.
