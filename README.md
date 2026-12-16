# SynapseCode

Minimalist C++20 code editor built with Dear ImGui and a decoupled headless CLI & AX/AI (Agent Experience / Agent Interface) core.

## Capabilities

- **Decoupled Core (`synapse_core`)**: Shared domain services for text editing, undo/redo command history, event bus, filesystem access, JSON localization, themes, plugins, Git/GitHub integration, build/run orchestration, and project analysis.
- **Project Intelligence**: Fast static analysis for C++ (`CMakeLists.txt`, `CMakePresets.json`, variable expansion) and Java/Kotlin (`settings.gradle(.kts)`, `build.gradle(.kts)`).
- **AX/AI Engine & Live IPC**: Structured tool registry (`project.*`, `code.*`, `git.*`, `github.*`, `theme.*`, `plugin.*`, `ax.manifest`) connected live between CLI and GUI over Unix domain sockets (Linux) and Named Pipes (Windows).
- **Headless CLI (`synapse-cli`)**: Direct terminal and JSON-RPC (`ax repl`) interface for code navigation, edits, project inspection, diagnostics (`targets`, `artifacts`, `plan`), builds, and configuration management.
- **Box-Based Responsive GUI (`synapsecode`)**: Dear ImGui + GLFW + OpenGL3 interface with customizable JSON themes, runtime JSON i18n (`en`, `es`), inline partial agent diff review, and native C-ABI plugin support.

## Installation

Prebuilt installers for **Windows (x64)** and **Linux (x86_64)** are published on the [GitHub Releases](https://github.com/XGGMasterX/synapseCode/releases) page:

- **Windows**:
  - `SynapseCode-<version>-win64-setup.exe`: NSIS graphical installer (Start Menu/Desktop shortcuts, PATH integration, uninstaller).
  - `SynapseCode-<version>-win64-portable.zip`: Portable bundle without installation.
- **Linux**:
  - `synapsecode_<version>_amd64.deb`: Native Debian/Ubuntu package (`sudo apt install ./synapsecode_<version>_amd64.deb`).
  - `SynapseCode-<version>-linux-x86_64.sh`: CPack self-extracting installer.
  - `SynapseCode-<version>-linux-x86_64-portable.tar.gz`: Universal bundle with `./install.sh [--user | --system | --prefix <dir>]` and `./uninstall.sh`.

## Build from Source

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
```

### Build Local Installers

Linux:
```bash
./scripts/build-installers.sh 0.0.1
```

Windows (MSVC Developer PowerShell):
```powershell
.\scripts\build-installers.ps1 -Version 0.0.1
```

## CI & Automated Releases

- **Compatibility CI** (`.github/workflows/ci-compatibility.yml`): Builds, validates CLI commands, and checks installer packaging on both `ubuntu-latest` (GCC) and `windows-latest` (MSVC) on every push and pull request to `main`.
- **Release & Installer Updater** (`.github/workflows/release-installers.yml`): Triggered automatically on `v*` tag pushes or manually via GitHub Actions `workflow_dispatch` (specifying a version) to build fresh Windows + Linux installers, generate `SHA256SUMS.txt`, and create or update the complete GitHub Release.

## Usage

### GUI

```bash
synapsecode [workspace_path]
```

### CLI

```bash
synapse-cli inspect [path] --json
synapse-cli targets [path] --executables --no-tests
synapse-cli plan run [path]
synapse-cli artifacts [path]
synapse-cli tree [path] --json
synapse-cli config get [key] --workspace [path] --json
synapse-cli config set <key> <value> --workspace [path] --json
synapse-cli ax manifest
synapse-cli ax exec project.inspect --args '{"path":"."}'
synapse-cli ax repl
```
