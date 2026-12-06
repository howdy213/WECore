中文 | [English](README_en.md)

# WECore

WECore 是面向 Qt 6 的插件化桌面应用核心框架，用于快速搭建可扩展的桌面程序。它把插件管理、Widget 管理、配置管理、路径处理、服务注册、崩溃保护与持久化标识等通用能力封装起来，开发者只需关注业务插件，即可通过动态库或外部可执行文件扩展应用。

## 设计目标

- **可扩展**：新增功能以插件形式接入，不必修改外壳。
- **可恢复**：插件崩溃可被记录、重试或临时禁用，避免启动死循环。
- **可组合**：插件之间通过 Widget、事件总线与服务调用协作，不直接依赖彼此的头文件。
- **可配置**：统一的配置模型与设置界面，支持模板、类型校验与运行时修改。

## 主要特性

### 插件系统

- **双模式插件**：同时支持 Qt 插件（动态库）与外部可执行文件（虚拟插件）。
- **统一接口**：插件实现 `WPluginInterface`（`init` / `recMsg` / `deinit`）即可被框架管理。
- **永久 UUID**：每个插件在 `init()` 中提供全局唯一的固定 UUID，用于跨会话识别、崩溃恢复与更新检测。
- **状态机**：框架维护 `Disabled` → `NotInstalled` → `Installed` → `Running` 状态，并支持启用、禁用与停止。
- **生命周期**：`WPluginManager` 统一处理注册、加载、初始化、卸载与消息路由，并校验 UUID 冲突。

### 崩溃保护与恢复

- 在每次 `initPlugin()` / `initWidget()` 前写入持久化崩溃标记，成功后清除；进程异常终止时，残留记录即标识上次崩溃的组件。
- 启动时读取残留记录，通过可重写的虚方法自定义处理策略，避免反复启动失败。

### Widget 管理

- 插件可注册 `QObject` 派生类作为 Widget，并赋予稳定的永久 UUID。
- 支持属性存取、模式匹配的事件订阅/发布，以及带超时的请求-应答交互。
- `initWidget()` 阶段自动调用初始化逻辑，并集成崩溃标记。

### 配置管理

- `WMetaDocument` 管理 JSON 配置，支持从文件或字符串加载/保存。
- `WConfig` 提供带类型的配置项、嵌套结构、JSON/INI 序列化、线程安全访问与基于模板的结构定义。
- **临时值与持久值**：设置页编辑写入临时值，保存时提交为持久值；提交成功后会对本次变更的项发出 `configChanged`，并把持久值同步，保证“通知”与“读取”一致。
- `WConfigViewer` / `WConfigWidget` 按模板生成分组编辑器、校验并回写；`WPluginMetaSchema` 声明插件元数据字段，缺失字段也会以默认值显示。
- 支持自定义 display 项：插件可在设置模板中放置容器项，并由 `setItemAdjuster` 填装自定义面板（例如“关于”页）。

### 加载、热插拔与稳定性

- `WPluginLoader` 统一编排加载流程（依赖排序、可选依赖、主控件选举、失败回滚）；`WPluginManager` 只负责注册与状态。
- `WPluginWatcher` 监听插件目录，运行期新增或更新插件时自动热插拔。
- `WPluginRecovery` 跨进程统计崩溃次数，自动重试失败插件，并在连续崩溃后临时禁用。

### 插件包与存储布局

- 描述文件分为容器（`packages/plugins.json`，通过 `Plugins` 列出子节点）与叶子（插件自身 JSON），扫描器据此构建插件树。
- 插件运行期配置写入 `<module>/data/<LocalUuid>/config.json`，业务数据位于同级 `data/`，并按需创建 `config` / `logs` / `temp` / `resource` 子目录；安装目录中的描述文件不会被修改。
- `WPluginPackager` 支持把插件目录导出为 `.zip`，或从包导入并注册；包根目录的 `we-bundle.json` 清单可在导入前校验依赖与内容。

### 单实例、URL 协议与快捷方式

- `WInstanceGuard` 保证单实例运行，第二次启动会把参数转发给已运行实例后退出。
- `WUrlScheme` 管理应用自身的 `we-<5位数字>://` 协议与插件注册的可读协议名；`WLocalServer` 在 `127.0.0.1` 提供同名 HTTP 入口，两者都把请求发布到事件总线。
- `WShortcut` 生成指向当前程序并携带 URL 参数的 Windows 快捷方式。

### 界面组件与风格

- `NavSideBar` 提供 Fluent 风格导航栏（图标栏 / 可展开面板），并内置统一的自绘图标按钮。
- `WStyle` 抽象外观切换，内置 `WDefaultStyle`、`WFluentStyle`、`WQssStyle` 与深浅两套主题的 `WSkyStyle`。
- `WUIPageService` 描述插件贡献的界面页，外壳无需包含插件私有头文件；侧边栏元数据支持主项与脚注项（含图标），因此可以有多个脚注入口。

### 国际化

- 源码中的界面文案统一使用英文并以 `tr()` 标记，仅维护中文（`zh_CN`）翻译；构建时通过 `lrelease embed_translations` 生成 `:/i18n/WECore_zh_CN.qm` 并嵌入库资源。

### 服务注册与调用

- `WServiceRegistry` 允许插件注册命名服务并自动关联请求主题；`WServiceProxy` 提供异步、带超时的服务调用，支持 future 与回调两种模式。

### 路径工具

- `WPath` 提供可执行文件路径、插件路径、目录提取、相对路径解析等实用功能，兼容 Windows 与跨平台场景。

## 模块结构

| 类 / 文件 | 功能描述 |
| --- | --- |
| `WPluginManager` | 插件管理器：注册、加载、初始化、状态控制、消息发送、UUID 检查与崩溃恢复。 |
| `WPlugin` | 插件实例，封装动态库或外部程序的元数据、状态与生命周期。 |
| `WPluginInterface` | 插件必须实现的纯虚接口（`init` / `recMsg` / `deinit`）。 |
| `WPluginLoader` | 加载流水线：依赖解析与排序、主控件选举、异常隔离与失败回滚。 |
| `WPluginWatcher` | 插件目录监听与运行期热插拔。 |
| `WPluginRecovery` | 跨进程崩溃检测、失败重试与连续崩溃后的临时禁用。 |
| `WPluginPackager` | 插件目录与 `.zip` 包之间的导入/导出，含 `we-bundle.json` 清单校验。 |
| `WPluginMetaSchema` | 插件元数据字段的枚举式描述，供元数据编辑器生成控件。 |
| `WVirtualPlugin` | 外部可执行文件的适配器，将程序调用转为事件总线交互。 |
| `WWidgetManager` | Widget 管理中心：注册、属性读写、事件订阅/发布与崩溃恢复。 |
| `WMetaDocument` | JSON 配置文档类，提供 JSON 的加载与生成。 |
| `WConfig` | 灵活、层级化的配置管理库。 |
| `WConfigViewer` / `WConfigWidget` | 按模板生成设置界面、校验并回写配置。 |
| `WPath` | 路径工具：模块路径获取、相对/绝对路径转换。 |
| `WServiceRegistry` | 服务注册表：服务名到事件主题的映射，并与提供者生命周期绑定。 |
| `WServiceProxy` | 异步服务调用代理，基于事件总线实现请求/应答。 |
| `WUIPageService` | 插件贡献 UI 页面的服务契约，含侧边栏主项/脚注项元数据。 |
| `WInstanceGuard` | 单实例守卫：拒绝重复启动并转发参数。 |
| `WUrlScheme` | 应用与插件的自定义 URL 协议注册与分发。 |
| `WLocalServer` | 与 URL 协议对应的本地 HTTP 入口。 |
| `WShortcut` | 生成携带 URL 参数的 Windows 快捷方式。 |
| `NavSideBar` | Fluent 风格导航栏与自绘图标按钮。 |
| `WStyle` 系列 | 外观切换：默认 / Fluent / QSS / Sky（浅色与深色）。 |
| `WEBase` / `WEBaseData` | 全局数据中心，持有各管理器实例与配置。 |
| `WEClass` | 管理器工厂，提供 `configManager()`、`pluginManager()` 等访问接口。 |

## 数据与包结构

- `packages/plugins.json`：插件容器描述文件，`Plugins` 下列出子节点（插件叶子 JSON 或更深层容器）。
- `packages/<plugin>.json`：插件叶子描述文件，至少包含 `File`（指向 DLL）与可选元数据；安装目录中的文件只读，框架不会回写。
- `<module>/data/<LocalUuid>/config.json`：插件实例的运行期配置；崩溃计数、启用状态等由框架维护。
- `<module>/data/<LocalUuid>/data/`：交给插件的业务数据目录，包含 `config` / `logs` / `temp` / `resource` 子目录。

## 构建

- 工具链：Qt 6.11.2 MinGW 64 位（`C:\Qt\6.11.2\mingw_64` + `C:\Qt\Tools\mingw1310_64`），不使用 MSVC / LLVM-MinGW。
- 构建步骤：

```bat
qmake WECore.pro
mingw32-make -j8
```

- 输出目录：`../../src/release/wecore.dll`（Debug 为 `../../src/debug`）。
- 翻译：修改 `translations/WECore_zh_CN.ts` 后重新构建即可，`lrelease` 与资源嵌入由 qmake 自动完成。

## 依赖

- **Qt 6**（Widgets / StateMachine / Network / Svg）
- 操作系统：Windows，跨平台需要适配。

## 快速开始

1. **引入 WECore** 到 Qt 项目（源码或静态/动态库）。
2. 创建主程序（可参考 [WidgetExplorer](https://github.com/howdy213/WidgetExplorer)），初始化 `WEBase` 并加载配置与插件列表。
3. 实现自己的插件。
4. 在配置文件中注册插件路径，启动程序即可自动加载。
5. 编写 Widget（继承 `QObject` 并实现 `initWidget()`），通过 Widget 管理器注册为插件的一部分。
6. 按需实现服务注册与通信。

详细步骤与示例代码请参阅示例项目。

## 许可证

WECore 使用 Apache License 2.0，详见 [LICENSE](LICENSE)。

Qt: [LGPLv3 许可证](licenses/LICENSE.LESSER-Qt)
