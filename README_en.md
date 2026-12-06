English | [中文](README.md)

# WECore

WECore is a Qt 6 plugin-oriented core framework for building extensible desktop applications. It packages the common infrastructure — plugin management, widget management, configuration, path utilities, service registration, crash protection and persistent identity — so developers can focus on business plugins and extend the app through dynamic libraries or external executables.

## Design Goals

- **Extensible**: new features plug in without changing the shell.
- **Recoverable**: plugin crashes are recorded, retried or temporarily disabled to avoid startup loops.
- **Composable**: plugins collaborate through widgets, the event bus and services, without depending on each other's private headers.
- **Configurable**: a unified configuration model and settings UI with templates, type validation and runtime updates.

## Key Features

### Plugin System

- **Dual-mode plugins**: both Qt plugins (dynamic libraries) and external executables (virtual plugins).
- **Unified interface**: implement `WPluginInterface` (`init` / `recMsg` / `deinit`) and the framework manages the plugin.
- **Permanent UUID**: every plugin provides a globally unique, permanently fixed UUID in `init()`, used for cross-session identity, crash recovery and update detection.
- **State machine**: the framework tracks `Disabled` → `NotInstalled` → `Installed` → `Running`, with enable, disable and stop controls.
- **Lifecycle**: `WPluginManager` handles registration, loading, initialization, unloading and message routing, and validates UUID conflicts.

### Crash Protection and Recovery

- A persistent crash marker is written before each `initPlugin()` / `initWidget()` and cleared on success; a leftover record after an unexpected exit identifies the component that crashed last.
- On startup, leftover records are read and can be handled through overridable virtual methods, preventing repeated startup failures.

### Widget Manager

- Plugins can register `QObject`-derived classes as widgets with a stable permanent UUID.
- Supports property access, pattern-matching event subscribe/publish, and timeout-based request-reply interaction.
- `initWidget()` automatically invokes each widget's initialization, with crash markers integrated.

### Configuration Management

- `WMetaDocument` manages JSON configuration with load/save from files or strings.
- `WConfig` provides typed items, nested structures, JSON/INI serialization, thread-safe access and template-based structure definitions.
- **Temporary vs. persistent values**: the settings UI writes temporary values, and saving commits them as persistent values. After a successful save, `configChanged` is emitted for the items that changed and the persistent values are synchronized, so notifications and reads stay consistent.
- `WConfigViewer` / `WConfigWidget` generate grouped editors from a template, validate input and write values back; `WPluginMetaSchema` declares plugin metadata fields so missing keys still show defaults.
- Custom display items are supported: a plugin can place a container item in its settings template and fill it through `setItemAdjuster` (for example, an "About" panel).

### Loading, Hot-plug and Stability

- `WPluginLoader` orchestrates the load pipeline (dependency ordering, optional dependencies, main-widget election, rollback); `WPluginManager` keeps registration and state only.
- `WPluginWatcher` watches the package directory and hot-plugs added or updated plugins at runtime.
- `WPluginRecovery` tracks crashes across runs, retries failed plugins, and temporarily disables one after repeated crashes.

### Plugin Packages and Storage Layout

- Descriptors come in two kinds: containers (`packages/plugins.json`, listing children under `Plugins`) and leaves (the plugin's own JSON). The scanner builds the plugin tree from them.
- Runtime settings are written to `<module>/data/<LocalUuid>/config.json`; business data lives in the sibling `data/` folder with `config` / `logs` / `temp` / `resource` created on demand. Descriptors in the installation folder are never modified.
- `WPluginPackager` exports plugin folders to a `.zip` bundle or imports one back into the plugin list; a `we-bundle.json` manifest at the archive root allows dependencies and contents to be validated before import.

### Single Instance, URL Schemes and Shortcuts

- `WInstanceGuard` keeps a single instance alive: a second launch forwards its arguments to the running process and exits.
- `WUrlScheme` manages the application's own `we-<5 digits>://` scheme and readable schemes registered by plugins; `WLocalServer` exposes the same entry point over HTTP on `127.0.0.1`. Both publish requests on the event bus.
- `WShortcut` creates Windows shortcuts that point at the current executable and carry a URL argument.

### UI Building Blocks and Styles

- `NavSideBar` provides a Fluent navigation bar (icon rail / expandable panel) with self-painted icon buttons.
- `WStyle` abstracts appearance switching; built-in implementations are `WDefaultStyle`, `WFluentStyle`, `WQssStyle` and `WSkyStyle` with light and dark themes.
- `WUIPageService` describes UI pages contributed by plugins so shells need no plugin-private headers; sidebar metadata supports main and footer items (with icons), allowing multiple footer entries.

### Internationalization

- User-visible strings in the sources are English and marked with `tr()`; only the Chinese (`zh_CN`) translation is maintained. At build time, `lrelease embed_translations` generates `:/i18n/WECore_zh_CN.qm` and embeds it into the library resource.

### Service Registration and Invocation

- `WServiceRegistry` lets plugins register named services and automatically associates them with request topics; `WServiceProxy` provides asynchronous, timeout-enabled service calls with both future and callback patterns.

### Path Utilities

- `WPath` provides executable path, plugin path, directory extraction and relative-path resolution, compatible with Windows and cross-platform scenarios.

## Module Structure

| Class / File | Description |
| --- | --- |
| `WPluginManager` | Plugin manager: registration, loading, initialization, state control, message dispatch, UUID checking and crash recovery. |
| `WPlugin` | Plugin instance encapsulating metadata, state and lifecycle of a dynamic library or external program. |
| `WPluginInterface` | Pure virtual interface every plugin implements (`init` / `recMsg` / `deinit`). |
| `WPluginLoader` | Load pipeline: dependency resolution and ordering, main-widget election, isolation and rollback. |
| `WPluginWatcher` | Package-directory watcher and runtime hot-plug. |
| `WPluginRecovery` | Cross-run crash detection, retry and temporary disable after repeated crashes. |
| `WPluginPackager` | Import/export between plugin folders and `.zip` bundles, validating the `we-bundle.json` manifest. |
| `WPluginMetaSchema` | Enumerated description of plugin metadata fields used by the metadata editor. |
| `WVirtualPlugin` | Adapter for external executables, converting program invocation into event-bus interaction. |
| `WWidgetManager` | Widget management: registration, property access, event subscribe/publish and crash recovery. |
| `WMetaDocument` | JSON configuration document class with JSON loading and generation. |
| `WConfig` | Flexible, hierarchical configuration management library. |
| `WConfigViewer` / `WConfigWidget` | Generate the settings UI from a template, validate and write values back. |
| `WPath` | Path utilities: module paths and relative/absolute conversion. |
| `WServiceRegistry` | Service registry mapping service names to event topics and provider lifecycles. |
| `WServiceProxy` | Asynchronous service invocation proxy implementing request/reply over the event bus. |
| `WUIPageService` | Service contract for plugin-contributed UI pages, including sidebar main/footer metadata. |
| `WInstanceGuard` | Single-instance guard that refuses duplicates and forwards arguments. |
| `WUrlScheme` | Custom URL scheme registration and dispatch for the app and plugins. |
| `WLocalServer` | Local HTTP entry point mirroring the URL scheme. |
| `WShortcut` | Creates Windows shortcuts carrying a URL argument. |
| `NavSideBar` | Fluent navigation bar with self-painted icon buttons. |
| `WStyle` family | Appearance switching: default / Fluent / QSS / Sky (light and dark). |
| `WEBase` / `WEBaseData` | Global data center holding manager instances and configuration. |
| `WEClass` | Manager factory exposing `configManager()`, `pluginManager()`, etc. |

## Data and Package Layout

- `packages/plugins.json`: plugin container descriptor; `Plugins` lists child nodes (plugin leaves or deeper containers).
- `packages/<plugin>.json`: plugin leaf descriptor holding at least `File` (the DLL) plus optional metadata. Files in the installation folder are read-only and never written back.
- `<module>/data/<LocalUuid>/config.json`: runtime settings of one plugin instance; crash counters and the enable flag are maintained by the framework.
- `<module>/data/<LocalUuid>/data/`: the business data folder handed to the plugin, containing `config` / `logs` / `temp` / `resource` sub-folders.

## Building

- Toolchain: Qt 6.11.2 MinGW 64-bit (`C:\Qt\6.11.2\mingw_64` + `C:\Qt\Tools\mingw1310_64`); MSVC and LLVM-MinGW are not used.
- Steps:

```bat
qmake WECore.pro
mingw32-make -j8
```

- Output: `../../src/release/wecore.dll` (`../../src/debug` for Debug builds).
- Translations: edit `translations/WECore_zh_CN.ts` and rebuild; qmake runs `lrelease` and embeds the result automatically.

## Dependencies

- **Qt 6** (Widgets / StateMachine / Network / Svg)
- Operating system: Windows; cross-platform adaptation required.

## Quick Start

1. **Add WECore** to your Qt project (source code or static/dynamic library).
2. Create the main application (see [WidgetExplorer](https://github.com/howdy213/WidgetExplorer)), initialize `WEBase`, and load configuration and the plugin list.
3. Implement your own plugins.
4. Register plugin paths in the configuration file; they load automatically at startup.
5. Write widgets (inherit `QObject` and implement `initWidget()`) and register them with the Widget Manager as part of a plugin.
6. Implement service registration and communication as needed.

For detailed steps and sample code, refer to the sample projects.

## License

WECore is released under the Apache License 2.0. See [LICENSE](LICENSE) for details.

Qt: [LGPLv3 License](licenses/LICENSE.LESSER-Qt)
