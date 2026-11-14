中文 | [English](README_en.md)

# WECore

WECore 是一个基于 Qt 6 的插件化应用程序核心框架，为构建可扩展的桌面应用提供基础支撑。  
它封装了插件管理、Widget 管理、配置管理、路径处理、服务注册、崩溃保护以及持久化标识等通用功能，允许开发者通过动态库或外部可执行文件（.exe / .bat）快速扩展应用能力。

## 主要特性

### 🧩 强大的插件系统
- **双模式插件**：同时支持 Qt 插件（动态库）和外部可执行文件（虚拟插件）。  
- **统一接口**：所有插件只需实现 `WPluginInterface`（`init` / `recMsg` / `deinit`），即可被框架管理。  
- **身份与状态**：  
  - **永久 UUID**：每个插件在 `init()` 中必须提供一个全局唯一的永久固定 UUID，用于跨会话稳定识别，支持崩溃恢复与更新检测。  
  - **插件状态**：框架维护 `Disabled` → `NotInstalled` → `Installed` → `Running` 的状态机，并支持启用/禁用/停止等控制操作。  
- **生命周期管理**：`WPluginManager` 统一处理加载、初始化、卸载、消息路由，并强制执行永久 UUID 校验与冲突检测。

### 🛡️ 崩溃保护与恢复
- 框架内置崩溃标记单例，在每次调用 `initPlugin()` / `initWidget()` 前写入持久化 JSON 记录，成功后自动清除。若进程意外终止，残留记录即标识上次崩溃的组件。  
- **恢复流程**：启动读取残留记录，通过可重写的虚方法让开发者自定义处理策略，避免反复启动失败。

### 🧱 Widget 管理器
- 插件可通过 `WWidgetManager` 注册自己的 `QObject` 派生类作为 Widget，并赋予稳定的全局唯一 ID（即永久 UUID）。  
- 支持属性存取、模式匹配的事件订阅/发布，以及基于请求‑应答的超时交互。  
- 在 `initWidget()` 阶段自动调用每个 Widget 的初始化逻辑，并集成崩溃标记，确保异常可追溯。

### ⚙️ 配置管理
- 使用 `WMetaDocument`管理 JSON 配置文件，支持从文件或字符串加载/保存。  
- 提供方便的宏 `PClass`、`PData`、`PPlugin` 快速访问核心管理器实例。
- 提供 `WConfig` 库进行便捷的配置管理，支持带类型的配置项**、**嵌套结构**、**JSON/INI 序列化**、**UI 集成**、**线程安全访问以及基于模板的结构定义。
- `WConfigViewer` / `WConfigWidget` 负责可视化编辑：按模板生成分组控件、校验并回写配置；`WPluginMetaSchema` 声明插件元数据字段，使缺失字段也能以默认值显示并编辑。

### 🔌 插件加载、热插拔与稳定性
- `WPluginLoader` 统一编排插件加载流程（依赖排序、可选依赖、主控件选举、失败回滚），`WPluginManager` 只负责注册与状态。
- `WPluginWatcher` 监听插件目录，运行期新增/更新插件时自动热插拔。
- `WPluginRecovery` 跨进程统计崩溃次数，自动重试失败插件，并在连续崩溃后临时禁用，避免启动死循环。

### 📦 插件包与存储布局
- 描述文件分为容器（`packages/plugins.json`，通过 `Plugins` 列出子节点）与叶子（插件自身的 JSON），扫描器据此构建插件树。
- 插件运行期配置写入自身数据目录 `<module>/data/<LocalUuid>/config.json`，业务数据位于同级的 `data/`，并自动创建 `config` / `logs` / `temp` / `resource` 子目录，安装目录下的描述文件不会被修改。
- `WPluginPackager` 支持把插件目录导出为 `.zip` 包，或从包导入并注册到插件列表；包根目录带有 `we-bundle.json` 清单，导入前即可校验依赖与内容。

### 🖥️ 单实例、URL 协议与快捷方式
- `WInstanceGuard` 保证应用单实例运行，第二次启动会把命令行参数转发给已运行实例后退出。
- `WUrlScheme` 管理应用自身的 `we-<5位数字>://` 协议与插件注册的可读协议名，`WLocalServer` 在 `127.0.0.1` 上提供同名 HTTP 入口，两者都把请求发布到事件总线。
- `WShortcut` 生成指向当前程序并携带 URL 参数的 Windows 快捷方式，行为与打开自定义协议链接一致。

### 🎨 界面组件与风格
- `NavSideBar` 提供 Fluent 风格导航栏（图标栏 / 可展开面板），并内置统一的自绘图标按钮。
- `WStyle` 抽象外观切换，内置 `WDefaultStyle`、`WFluentStyle`、`WQssStyle` 与深浅两套主题的 `WSkyStyle`。

### 🌐 国际化
- 源码中的界面文案全部使用英文并以 `tr()` 标记，仅维护中文（`zh_CN`）翻译；编译时通过 `lrelease embed_translations` 生成 `:/i18n/WECore_zh_CN.qm` 并嵌入库资源。

### 🌐 服务注册与调用
- `WServiceRegistry` 允许插件注册命名服务，自动关联请求主题；通过 `WServiceProxy` 可进行异步、带超时的服务调用，支持 future 或回调两种模式。

### 📦 路径工具
- `WPath` 提供可执行文件路径、插件路径、目录提取、相对路径解析等实用功能，兼容 Windows 与跨平台场景。

## 模块结构

| 类 / 文件               | 功能描述                                                     |
| ----------------------- | ------------------------------------------------------------ |
| `WPluginManager`        | 插件管理器，负责插件的注册、加载、初始化、状态控制、消息发送以及永久 UUID 检查与崩溃恢复。 |
| `WPlugin`               | 插件实例类，封装动态库或外部程序的元数据、状态与生命周期。   |
| `WPluginInterface`      | 所有插件必须实现的纯虚接口（`init` / `recMsg` / `deinit`）。 |
| `WPluginLoader`         | 插件加载流水线：依赖解析与排序、主控件选举、异常隔离与失败回滚。 |
| `WPluginWatcher`        | 插件目录监听与运行期热插拔。                                 |
| `WPluginRecovery`       | 跨进程崩溃检测、失败重试与连续崩溃后的临时禁用。             |
| `WPluginPackager`       | 插件目录与 `.zip` 包之间的导入/导出，含 `we-bundle.json` 清单校验。 |
| `WPluginMetaSchema`     | 插件元数据字段的枚举式描述，供元数据编辑器生成控件。         |
| `WVirtualPlugin`        | 外部可执行文件的适配器，将程序调用转为事件总线交互。         |
| `WWidgetManager`        | Widget 管理中心，负责 Widget 注册、属性读写、事件订阅/发布、崩溃恢复。 |
| `WMetaDocument`         | JSON 配置文档类，继承自 `WMetaData<QVariant>`，提供 JSON 的加载与生成。 |
| `WPath`                 | 路径工具类，支持模块路径获取、相对/绝对路径转换。            |
| `WServiceRegistry`      | 服务注册表，将服务名映射到事件主题，并与提供者生命周期绑定。 |
| `WServiceProxy`         | 异步服务调用代理，基于事件总线实现请求/应答。                |
| `WUIPageService`        | 插件贡献 UI 页面的服务契约，外壳无需包含插件私有头文件。    |
| `WInstanceGuard`        | 单实例守卫：拒绝重复启动并把参数转发给已运行实例。           |
| `WUrlScheme`            | 应用与插件的自定义 URL 协议注册与分发。                      |
| `WLocalServer`          | 与 URL 协议对应的本地 HTTP 入口，请求经事件总线应答。        |
| `WShortcut`             | 生成携带 URL 参数的 Windows 快捷方式。                       |
| `NavSideBar`            | Fluent 风格导航栏与自绘图标按钮。                            |
| `WStyle` 系列           | 外观切换：默认 / Fluent / QSS / Sky（浅色与深色）。          |
| `WEBase` / `WEBaseData` | 全局数据中心，持有各管理器实例、配置等。                     |
| `WEClass`               | 管理器工厂，对外提供 `configManager()`、`pluginManager()` 等访问接口。 |
| `WConfig`库             | 灵活、层级化的 Qt 配置管理系统。                             |

## 数据与包结构

- `packages/plugins.json`：插件容器描述文件，`Plugins` 下列出子节点（插件叶子 JSON 或更深层容器）。
- `packages/<plugin>.json`：插件叶子描述文件，至少包含 `File`（指向 DLL）与可选元数据；安装目录中的文件只读，框架不会回写。
- `<module>/data/<LocalUuid>/config.json`：插件实例的运行期配置，崩溃计数、启用状态等由框架维护。
- `<module>/data/<LocalUuid>/data/`：交给插件的业务数据目录，包含 `config` / `logs` / `temp` / `resource` 子目录。

## 构建

- 工具链：Qt 6.11.2 MinGW 64-bit 套件（`C:\Qt\6.11.2\mingw_64` + `C:\Qt\Tools\mingw1310_64`），不使用 MSVC / LLVM-MinGW。
- 构建步骤：

```bat
qmake WECore.pro
mingw32-make -j8
```

- 输出目录：`../../src/release/wecore.dll`（Debug 为 `../../src/debug`）。
- 翻译：修改 `translations/WECore_zh_CN.ts` 后重新构建即可，`lrelease` 与资源嵌入由 qmake 自动完成。

## 依赖

- **Qt 6**（Widgets / StateMachine / Network / Svg）
- 操作系统：Windows，跨平台需适配。

## 快速开始

1. **引入 WECore** 到你的 Qt 项目中（源码或静态/动态库）。  
2. 创建主程序（参考 [WidgetExplorer](https://github.com/ClassToolsLab/WidgetExplorer)），初始化 `WEBase` 并加载配置与插件列表。  
3. 实现自己的插件。  
4. 在配置文件中注册插件路径，启动程序即可自动加载。  
5. 编写 Widget（继承 `QObject` 并实现 `initWidget()` 方法），通过 Widget 管理器注册为插件的一部分。
6. 实现服务注册，通信等功能。

详细步骤与示例代码请参阅示例项目。

## 许可证

WECore 使用 Apache License 2.0 开源许可证，详细信息请参阅项目[LICENSE](LICENSE) 文件

Qt: [LGPLv3 许可证](licenses/LICENSE.LESSER-Qt)