# SynapseCode

Minimalist C++20 code editor built with Dear ImGui and a decoupled headless CLI & AX/AI (Agent Experience / Agent Interface) core.

## Capabilities

- **Decoupled Core (`synapse_core`)**: Shared domain services for text editing, undo/redo command history, event bus, filesystem access, JSON localization, workspace configuration, and project analysis.
- **Project Intelligence**: Fast static analysis for C++ (`CMakeLists.txt`, `CMakePresets.json`) and Java/Kotlin (`settings.gradle(.kts)`, `build.gradle(.kts)`).
- **AX/AI Engine**: Structured tool registry (`project.inspect`, `project.tree`, `project.config.get`, `project.config.set`, `code.read`, `code.write`, `code.patch`, `code.search`, `ax.manifest`) accessible from both CLI and GUI.
- **Headless CLI (`synapse-cli`)**: Direct terminal and JSON-RPC (`ax repl`) interface for code navigation, edits, project inspection, and configuration management.
- **Box-Based Responsive GUI (`synapsecode`)**: Dear ImGui + GLFW + OpenGL3 interface styled with structured container boxes, responsive breakpoints, and runtime JSON i18n (`en`, `es`).

## Build

```bash
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```

## Usage

### GUI

```bash
./build/synapsecode [workspace_path]
```

### CLI

```bash
./build/synapse-cli inspect [path] --json
./build/synapse-cli tree [path] --json
./build/synapse-cli config get [key] --workspace [path] --json
./build/synapse-cli config set <key> <value> --workspace [path] --json
./build/synapse-cli ax manifest
./build/synapse-cli ax exec project.inspect --args '{"path":"."}'
./build/synapse-cli ax repl
```
