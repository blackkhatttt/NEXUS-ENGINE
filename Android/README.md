# NEXUS Editor for Android

NEXUS Editor 0.6.0 is the Android project workspace for NEXUS ENGINE.

## Features
- Redesigned NEXUS Hub with project workspace cards and engine status.
- Custom blue/cyan bird launcher icon.
- Create NXS scripts directly from the project workspace; new scripts are saved in `Scripts/` and opened in the editor.
- Create projects using Android's Storage Access Framework.
- New projects use `project.nproject` as the canonical project manifest.
- Backward compatibility with earlier `project.nscene` and JSON-suffixed project markers.
- Automatic project detection when selecting a project folder or a parent folder containing projects.
- Native extension creation for `.nproject`, `.nscene` and `.nxs` files; the editor verifies the exact document name after creation.
- Recent project shortcut with persisted folder permission.
- Scene editor with Scene Tree, Inspector and interactive 2D viewport.
- Edit and run NXS scripts through the native C++ runtime.

## Project structure
```
MyProject/
├── project.nproject      # project manifest (JSON content, native extension)
├── Assets/
├── Scenes/
│   └── Main.nscene
└── Scripts/
    └── main.nxs
```

The project manifest is JSON and includes the project name, engine version, main scene and main NXS script. A scene file such as `Scenes/Main.nscene` stores the node hierarchy and transforms; the root-level `project.nscene` identifies the project itself.

## Automatic detection
Use **Open project** and select either:
- The project folder itself, containing `project.nproject` (canonical) or a legacy `project.nscene` marker.
- A parent folder whose immediate child folders contain one of those project markers.

If multiple projects are detected, the editor displays a selection list. The last opened project can be reopened from the home screen.

## Build
Requires JDK 17, Android SDK, NDK 27.0.12077973, CMake 3.22.1, and Gradle 8.9.

From the repository root:
```bash
cd Android
gradle assembleDebug
```

APK: `app/build/outputs/apk/debug/app-debug.apk`


### Native file extensions
- Project manifests use `.nproject`, scene documents use `.nscene`, and scripts use `.nxs`.
- Their contents remain readable JSON or text as appropriate; the file extension identifies the NEXUS format and is not replaced with `.json` or `.txt`.
- Android's Storage Access Framework receives a NEXUS-specific MIME type for each format. The editor verifies the returned document name and attempts to rename it back to the exact requested extension if a provider appends a generic suffix.
- Existing projects with `project.nscene`, `project.nscene.json`, or `project.nproject.json` remain detectable for compatibility.
