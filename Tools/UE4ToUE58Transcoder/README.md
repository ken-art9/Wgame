# UE4 To UE5.8 Asset Transcoder

This tool migrates UE4 content through the UE5.8 editor instead of editing `.uasset` files directly.

It can:

- copy a UE4 project's `Content` folder into this UE5.8 project
- load assets through the UE5.8 editor serialization path
- recompile Blueprint assets
- mark assets dirty and resave them in UE5.8 format
- optionally include maps
- fix redirectors after the save pass
- write CSV and JSON reports under `Saved/UE4ToUE58Transcode`

## Usage

From PowerShell:

```powershell
.\Tools\UE4ToUE58Transcoder\Run-UE4ToUE58Transcode.ps1 `
  -UE4Project "E:\Path\To\OldUE4Project\OldProject.uproject" `
  -CopyContent
```

If the UE4 content is already copied into this project:

```powershell
.\Tools\UE4ToUE58Transcoder\Run-UE4ToUE58Transcode.ps1 -Roots /Game/MyImportedFolder
```

If UE5.8 is installed somewhere else:

```powershell
.\Tools\UE4ToUE58Transcoder\Run-UE4ToUE58Transcode.ps1 `
  -UE58EditorCmd "D:\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
```

## Useful Flags

- `-DryRun`: scan and load assets without saving
- `-IncludeMaps`: include `World` and `Level` assets in the pass
- `-NoSave`: load and compile but skip saving
- `-NoFixRedirectors`: skip redirector cleanup
- `-Roots /Game/Foo,/Game/Bar`: limit processing to specific content roots

## Notes

- Make a backup or run under source control before saving migrated assets.
- Install UE 5.8 before running. This machine currently has the project associated with `5.8`, but the default script path expects `D:\Epic Games\UE_5.8`.
- C++ code plugins from the UE4 project still need source-level migration and rebuild. This tool handles asset serialization, Blueprint compile, redirector cleanup, and reporting.
