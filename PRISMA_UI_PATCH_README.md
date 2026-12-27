# MHiYH Prisma UI Schedule Patch

This project integrates a Prisma UI resident schedule manager directly into the existing **My Home Is Your Home SKSE NG** native plugin.

The main mod supplies MHiYH.dll and its native bridge. Package the optional interface with the separately maintained ESL and the PrismaUI directory from ui/en or ui/zh-CN.

- `MHiYHPrismaUI.esl`, containing a Lesser Power used as the UI entry point;
- `PrismaUI/views/MHiYH/`, containing the original HTML/CSS/JavaScript interface.

The original MCM remains available as a fallback. No existing PEX file or co-save format is changed.

See [the detailed Chinese guide](PRISMA_UI_PATCH_README_CN.md) for architecture, build, installation, testing, and troubleshooting instructions.

## Runtime layout

```text
MHiYHPrismaUI.esl
PrismaUI/views/MHiYH/index.html
PrismaUI/views/MHiYH/styles.css
PrismaUI/views/MHiYH/app.js
```

## Build

```powershell
cmake -S . -B build `
  -G "Visual Studio 17 2022" `
  -A x64 `
  -T "v143,version=14.38.33130" `
  -DCMAKE_TOOLCHAIN_FILE=C:/dev/vcpkg/scripts/buildsystems/vcpkg.cmake `
  -DVCPKG_TARGET_TRIPLET=x64-windows-v143 `
  -DVCPKG_OVERLAY_TRIPLETS="$PWD/triplets"

cmake --build build --config Release
```

Prisma UI 1.4.0/API v2 is expected by this prototype. `MHiYHPrismaUI.esl` must load after `MHiYH.esl`.

No Horde UI asset or design file is included; only the general integration architecture was studied.
