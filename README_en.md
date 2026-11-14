English | [中文](README.md)

# WECore

WECore is a Qt 6‑based plugin‑oriented application core framework that provides foundational support for building extensible desktop applications.  
It encapsulates common functionality such as plugin management, widget management, configuration handling, path utilities, service registration, crash protection, and persistent identification, allowing developers to rapidly extend application capabilities through dynamic libraries or external executables (.exe / .bat).

## Key Features

### 🧩 Powerful Plugin System

- **Dual‑mode plugins**: supports both Qt plugins (dynamic libraries) and external executables (virtual plugins) simultaneously.  
- **Unified interface**: every plugin only needs to implement `WPluginInterface` (`init` / `recMsg` / `deinit`) to be managed by the framework.  
- **Identity and state**:  
  - **Permanent UUID**: each plugin must provide a globally unique, permanently fixed UUID in its `init()` method. This UUID enables stable identification across sessions and supports crash recovery and update detection.  
  - **Plugin state**: the framework maintains a state machine with the transitions `Disabled` → `NotInstalled` → `Installed` → `Running`, and supports control operations such as enable, disable, and stop.  
- **Lifecycle management**: `WPluginManager` uniformly handles loading, initialization, unloading, and message routing, and enforces permanent UUID validation and conflict detection.

### 🛡️ Crash Protection and Recovery

- The framework incorporates a crash‑marker singleton. Before each call to `initPlugin()` / `initWidget()`, a persistent JSON record is written; it is automatically cleared upon success. If the process terminates unexpectedly, the remaining record identifies the component that crashed last.  
- **Recovery process**: on startup, leftover records are read, and overridable virtual methods allow developers to customize the handling strategy, preventing repeated startup failures.

### 🧱 Widget Manager

- Plugins can register their own `QObject`‑derived classes as widgets through `WWidgetManager`, assigning a stable globally unique ID (i.e., the permanent UUID).  
- Supports property access, pattern‑matching event subscribe/publish, and timeout‑based request‑reply interaction.  
- During the `initWidget()` stage, each widget’s initialization logic is automatically invoked, and crash markers are integrated to ensure traceability of exceptions.

### ⚙️ Configuration Management

- Uses `WMetaDocument` to manage JSON configuration files, supporting load/save from files or strings.  
- Provides convenient macros `PClass`, `PData`, `PPlugin` for quick access to core manager instances.
- Offers the `WConfig` library for convenient configuration management, supporting typed configuration items, nested structures, JSON/INI serialization, UI integration, thread‑safe access, and template‑based structure definitions.
- `WConfigViewer` / `WConfigWidget` render and write the configuration back: grouped editors are generated from the template, and `WPluginMetaSchema` declares plugin metadata fields so missing keys are still shown with their defaults.

### 🔌 Plugin Loading, Hot‑plug and Stability

- `WPluginLoader` orchestrates the shared load pipeline (dependency ordering, optional dependencies, main‑widget election, failure rollback); `WPluginManager` keeps registration and state only.
- `WPluginWatcher` watches the package directory and hot‑plugs added or updated plugins at runtime.
- `WPluginRecovery` tracks crashes across runs, retries failed plugins, and temporarily disables one after repeated crashes to avoid a start‑up loop.

### 📦 Plugin Packages and Storage Layout

- Descriptors come in two kinds: containers (`packages/plugins.json`, listing children under `Plugins`) and leaves (the plugin's own JSON). The scanner builds the plugin tree from them.
- Runtime settings are written to the plugin's own data folder `<module>/data/<LocalUuid>/config.json`; business data lives in the sibling `data/` folder, with `config` / `logs` / `temp` / `resource` created on demand. Descriptors in the installation folder are never modified.
- `WPluginPackager` exports plugin folders to a `.zip` bundle and imports one back into the plugin list; a `we-bundle.json` manifest at the archive root allows dependencies and contents to be validated before anything is written.

### 🖥️ Single Instance, URL Schemes and Shortcuts

- `WInstanceGuard` keeps a single instance alive: a second launch forwards its arguments to the running process and exits.
- `WUrlScheme` manages the application's own `we-<5 digits>://` scheme and readable schemes registered by plugins; `WLocalServer` exposes the same entry point over HTTP on `127.0.0.1`. Both publish requests on the event bus.
- `WShortcut` creates Windows shortcuts that point at the current executable and carry a URL argument, behaving exactly like opening a custom protocol link.

### 🎨 UI Building Blocks and Styles

- `NavSideBar` provides a Fluent navigation bar (icon rail / expandable panel) with self-painted icon buttons.
- `WStyle` abstracts appearance switching; built-in implementations are `WDefaultStyle`, `WFluentStyle`, `WQssStyle` and `WSkyStyle` with light and dark themes.

### 🌐 Internationalization

- Every user-visible string in the sources is English and marked with `tr()`; only the Chinese (`zh_CN`) translation is maintained. `lrelease embed_translations` generates `:/i18n/WECore_zh_CN.qm` and embeds it into the library resource at build time.

### 🌐 Service Registration and Invocation

- `WServiceRegistry` allows plugins to register named services, automatically associating them with request topics; `WServiceProxy` enables asynchronous, timeout‑enabled service calls, supporting both future and callback patterns.

### 📦 Path Utilities

- `WPath` provides practical functions such as executable path, plugin path, directory extraction, and relative path resolution, compatible with Windows and cross‑platform scenarios.

## Module Structure

| Class / File            | Description                                                  |
| ----------------------- | ------------------------------------------------------------ |
| `WPluginManager`        | Plugin manager, responsible for plugin registration, loading, initialization, state control, message dispatch, permanent UUID checking, and crash recovery. |
| `WPlugin`               | Plugin instance class, encapsulating metadata, state, and lifecycle of a dynamic library or external program. |
| `WPluginInterface`      | Pure virtual interface that every plugin must implement (`init` / `recMsg` / `deinit`). |
| `WPluginLoader`         | Shared load pipeline: dependency resolution and ordering, main‑widget election, exception isolation and rollback. |
| `WPluginWatcher`        | Watches the package directory and hot‑plugs changes at runtime. |
| `WPluginRecovery`       | Cross‑run crash detection, retry of failed plugins and temporary disable after repeated crashes. |
| `WPluginPackager`       | Imports/exports plugin folders and `.zip` bundles, validating the `we-bundle.json` manifest. |
| `WPluginMetaSchema`     | Enumerated description of plugin metadata fields used by the metadata editor. |
| `WVirtualPlugin`        | Adapter for external executables, converting program invocation into event‑bus interaction. |
| `WWidgetManager`        | Widget management center, responsible for widget registration, property reading/writing, event subscribe/publish, and crash recovery. |
| `WMetaDocument`         | JSON configuration document class, inheriting from `WMetaData<QVariant>`, providing JSON loading and generation. |
| `WPath`                 | Path utility class, supporting module path retrieval and relative/absolute path conversion. |
| `WServiceRegistry`      | Service registry that maps service names to event topics and binds them to the provider’s lifecycle. |
| `WServiceProxy`         | Asynchronous service invocation proxy based on the event bus, implementing request/reply. |
| `WUIPageService`        | Service contract for UI pages contributed by plugins, so shells need no plugin‑private headers. |
| `WInstanceGuard`        | Single‑instance guard: refuses a second instance and forwards its arguments to the running one. |
| `WUrlScheme`            | Custom URL scheme registration and dispatch for the application and plugins. |
| `WLocalServer`          | Local HTTP entry point mirroring the URL scheme; requests are answered over the event bus. |
| `WShortcut`             | Creates Windows shortcuts that carry a URL argument. |
| `NavSideBar`            | Fluent navigation bar with self‑painted icon buttons. |
| `WStyle` family         | Appearance switching: default / Fluent / QSS / Sky (light and dark). |
| `WEBase` / `WEBaseData` | Global data center, holding manager instances, configuration, etc. |
| `WEClass`               | Manager factory, providing external access interfaces such as `configManager()`, `pluginManager()`. |
| `WConfig` library       | Flexible, hierarchical Qt configuration management system.   |

## Data and Package Layout

- `packages/plugins.json`: plugin container descriptor; `Plugins` lists child nodes (plugin leaves or deeper containers).
- `packages/<plugin>.json`: plugin leaf descriptor holding at least `File` (the DLL) plus optional metadata. Files in the installation folder are read‑only and never written back.
- `<module>/data/<LocalUuid>/config.json`: runtime settings of one plugin instance; crash counters and the enable flag are maintained by the framework.
- `<module>/data/<LocalUuid>/data/`: the business data folder handed to the plugin, containing `config` / `logs` / `temp` / `resource` sub‑folders.

## Building

- Toolchain: Qt 6.11.2 MinGW 64‑bit kit (`C:\Qt\6.11.2\mingw_64` + `C:\Qt\Tools\mingw1310_64`); MSVC and LLVM‑MinGW are not used.
- Steps:

```bat
qmake WECore.pro
mingw32-make -j8
```

- Output: `../../src/release/wecore.dll` (`../../src/debug` for Debug builds).
- Translations: edit `translations/WECore_zh_CN.ts` and rebuild; qmake runs `lrelease` and embeds the result automatically.

## Dependencies

- **Qt 6** (Widgets / StateMachine / Network / Svg)
- Operating system: Windows; cross‑platform adaptation required.

## Quick Start

1. **Add WECore** to your Qt project (source code or static/dynamic library).  
2. Create the main application (refer to [WidgetExplorer](https://github.com/ClassToolsLab/WidgetExplorer)), initialize `WEBase`, and load configuration and plugin list.  
3. Implement your own plugins.  
4. Register the plugin paths in the configuration file; they will be loaded automatically when the application starts.  
5. Write widgets (inherit `QObject` and implement the `initWidget()` method) and register them with the Widget Manager as part of a plugin.  
6. Implement service registration, communication, and other functionalities.

For detailed steps and example code, please refer to the sample projects.

## License

WECore is released under the Apache License 2.0. See the [LICENSE](LICENSE) file for details.

Qt: [LGPLv3 License](licenses/LICENSE.LESSER-Qt)