/**
 * @file wedef.h
 * @brief Core definitions, constants, macros, and forward declarations.
 *
 * This header provides the central version string, export macros,
 * global helper macros, and the `we::Consts` namespace with all
 * well‑known key strings used across the framework. It also
 * forward‑declares every major class in the library.
 *
 * @author howdy213
 * @date 2026-09-25
 * @version 2.1.0
 *
 * Copyright 2025-2026 howdy213
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#ifndef WEDEF_H
#define WEDEF_H

#include <QtGlobal>

// Token pasting / stringification helpers. The two-level LS/MS/EX forms force
// their arguments to expand before pasting or stringifying.
#define EX(a) a
#define _LS(a, b) a##b
#define LS(a, b) _LS(a, b)
#define _MS(a) #a
#define MS(a) _MS(a)
#define _WE_VERSION 2.0.0
#define WE_VERSION MS(_WE_VERSION)

/// Export marker when building the library.
#if defined(WE_LIBRARY)
#define WE_EXPORT Q_DECL_EXPORT
#else
#define WE_EXPORT Q_DECL_IMPORT
#endif

/**
 * @brief Shortcut to retrieve the global WEBase instance.
 *
 * Equivalent to `we::WE::inst()`. Always returns a valid pointer
 * after the application has been initialised.
 */
#define WApp (WE::inst())

namespace we {

/**
 * @brief Well‑known constant strings used as keys, paths, etc.
 *
 * All constants are compile‑time `constexpr` values. They are
 * grouped into sub‑namespaces for clarity.
 */
namespace Consts {

constexpr auto WESender = "WidgetExplorer";

/**
 * @brief Plugin interface identifier.
 *
 * Must match the IID used with Q_DECLARE_INTERFACE and
 * Q_PLUGIN_METADATA.
 */
namespace PluginInterface {
constexpr auto IID = "QPlugins.WPluginManager.WPluginInterface";
} // namespace PluginInterface

/// Application‑level configuration keys.
namespace Config {
constexpr auto ConfigPath = "config/config.json";
/// Directory that holds the framework-level base settings, keeping the root
/// itself free of direct items.
constexpr auto Basic = "Basic";
constexpr auto Scale = "Scale";             ///< string(x.x)
constexpr auto Font = "Font";               ///< string(int)
constexpr auto DefaultMain = "DefaultMain"; ///< string(path)
constexpr auto Language = "Language";       ///< string(zh_CN|en_US)
constexpr auto Style = "Style";             ///< map(StyleName|Theme|StyleFile|ThemeFile)
constexpr auto UrlScheme = "UrlScheme";     ///< string; "we-<5 digits>" protocol of this instance
constexpr auto CustomUrlScheme =
    "CustomUrlScheme"; ///< string; optional readable protocol, e.g. "ClassSuite"
constexpr auto PluginSchemes =
    "PluginSchemes"; ///< map(scheme -> plugin id) registered by plugins
} // namespace Config

/// Plugin discovery / configuration keys.
namespace Plugins {
constexpr auto PluginConfigPath = "Path";
/// Runtime package directory. Deliberately not "plugins/", which Qt reserves
/// for its own plugin deployment (windeployqt), so the two never collide.
constexpr auto ConfigPath = "packages/plugins.json";
constexpr auto ConfigFolder = "packages/";
constexpr auto Plugins = "Plugins";
} // namespace Plugins

/// Package descriptor keys. A package is a container descriptor file
/// ("<dir>/<name>.json" listing further entries under "Plugins") that owns the
/// storage of the plugins it contains. Uuid and Version are optional.
namespace Package {
constexpr auto Name = "PackageName";  ///< string; package display name
constexpr auto Uuid = "Uuid";         ///< string(optional); package identifier
constexpr auto Version = "Version";   ///< string(optional); package version
constexpr auto DataPath = "DataPath"; ///< string(path); package storage root
/// File name of the per-instance configuration stored in the data folder.
constexpr auto ConfigFile = "config.json";
/// Standard sub-directories created under the package storage root.
constexpr auto DirTemp = "temp";     ///< cache
constexpr auto DirLogs = "logs";     ///< logs
constexpr auto DirData = "data";     ///< user data
constexpr auto DirConfig = "config"; ///< configuration data
constexpr auto DirResource =
    "resource"; ///< static resources the plugin depends on at runtime
} // namespace Package

/// Instance identity keys stored together with the plugin's business
/// configuration in `<module>/data/<localUuid>/config.json`, so moving the whole
/// installation keeps the instance mapping.
namespace Instance {
constexpr auto ConfigPathRel =
    "ConfigPathRel"; ///< string(path); descriptor, relative to the exe
} // namespace Instance

/// Bundle manifest keys. A bundle is the archive WPluginPackager writes: it
/// carries a manifest describing every package and plugin it contains, so an
/// import can be validated before anything is written to disk.
namespace Bundle {
constexpr auto ManifestName = "we-bundle.json"; ///< manifest at the archive root
constexpr auto FormatVersion = "FormatVersion"; ///< int; bundle format
constexpr int FormatVersionValue = 3;           ///< format written by this build
constexpr auto Generator = "Generator";         ///< string; writing tool
constexpr auto CreatedAt = "CreatedAt";         ///< string; ISO timestamp
constexpr auto Entries = "Entries";             ///< array of entry objects
constexpr auto Excluded = "Excluded";           ///< string list; omitted dirs
constexpr auto Key = "Key";                     ///< string; top-level folder key
constexpr auto Kind = "Kind";                   ///< string; package or plugin
constexpr auto Folder = "Folder";               ///< string; top-level folder
constexpr auto Descriptor = "Descriptor";       ///< string; descriptor path
constexpr auto Name = "Name";                   ///< string; display name
constexpr auto Uuid = "Uuid";                   ///< string; package/plugin id
constexpr auto Version = "Version";             ///< string; package/plugin version
constexpr auto Dependencies = "Dependencies";   ///< string list; required deps
constexpr auto OptionalDependencies =
    "OptionalDependencies";                     ///< string list; optional deps
constexpr auto KindPackage = "package";         ///< Kind of a container descriptor
constexpr auto KindPlugin = "plugin";           ///< Kind of a leaf descriptor
} // namespace Bundle

/// Message / data map keys.
namespace Data {
constexpr auto Plugin = "Plugin"; ///< WPlugin*
constexpr auto WEBase = "WE";     ///< WEBase*
constexpr auto Params = "Params"; ///< string(string list)
constexpr auto Data = "Data";     ///< string(string list)
constexpr auto IsMainWidget =
    "IsMainWidget"; ///< bool; identifies the elected main widget during init
constexpr auto Arguments =
    "Arguments"; ///< string(list); arguments delivered at runtime
constexpr auto Url = "Url"; ///< QUrl; link delivered to a plugin
constexpr auto RequestId =
    "RequestId"; ///< QString; identifies one local HTTP request
constexpr auto Response =
    "Response"; ///< QVariant; reply content published on Topics::UrlResponse
} // namespace Data

/// Event‑bus topics published by the framework itself.
namespace Topics {
constexpr auto Arguments =
    "we.arguments"; ///< QStringList in Data::Arguments; another instance forwarded
constexpr auto Url = "we.url"; ///< QUrl in Data::Url plus Data::Plugin
constexpr auto UrlRequest =
    "we.url.request"; ///< QUrl in Data::Url plus Data::RequestId
constexpr auto UrlResponse =
    "we.url.response"; ///< Data::RequestId plus Data::Response
} // namespace Topics

/// Plugin metadata keys.
namespace Plugin {
constexpr auto Version = "Version";         ///< string
constexpr auto Name = "Name";               ///< string
constexpr auto Init = "Init";               ///< string(string list)
constexpr auto Path = "Path";               ///< string(path)
constexpr auto RelativePath = "File";       ///< string(path)
constexpr auto Date = "Date";               ///< string
constexpr auto Author = "Author";           ///< string
constexpr auto Desc = "Desc";               ///< string
constexpr auto Homepage = "Homepage";       ///< string(url); project page, optional
constexpr auto Type = "Type";               ///< string
constexpr auto MainWidget = "MainWidget";   ///< bool
constexpr auto Autorun = "Autorun";         ///< bool
constexpr auto Admin = "Admin";             ///< bool
constexpr auto Depends = "Depends";         ///< string(string list)
constexpr auto DependsPath = "DependsPath"; ///< string(path list)
constexpr auto LocalUuid = "LocalUuid";     ///< string
constexpr auto Uuid = "Uuid";               ///< string
constexpr auto ConfigPath = "ConfigPath";   ///< string(path)
constexpr auto Enabled = "Enabled";         ///< bool; user enable/disable switch
constexpr auto ActiveMainWidget =
    "ActiveMainWidget"; ///< bool; the single main widget elected by the framework
constexpr auto Dependencies =
    "Dependencies"; ///< string(list); dependency UUIDs from the embedded metadata
constexpr auto OptionalDependencies =
    "OptionalDependencies"; ///< string(list); deps loaded in order when present,
                            ///< but never required
// Crash-recovery bookkeeping, maintained by the framework (see
// WPluginManager::detectCrashes and WPluginRecovery).
constexpr auto LoadGuard =
    "LoadGuard"; ///< bool; true while the backend is being loaded/initialised
constexpr auto CrashCount =
    "CrashCount"; ///< int; consecutive crashes detected across runs
constexpr auto LastCrash =
    "LastCrash"; ///< string; timestamp of the last detected crash
constexpr auto TempDisabled =
    "TempDisabled"; ///< bool; disabled automatically after repeated crashes
} // namespace Plugin

/// Widget metadata keys.
namespace Widget {
constexpr auto Name = "Name";             ///< string
constexpr auto Desc = "Desc";             ///< string
constexpr auto ParentUuid = "ParentUuid"; ///< string
} // namespace Widget

/// Publicly accessible objects (stored in a global container).
namespace Public {
constexpr auto PManager = "WPluginManager.pluginManager"; ///< WPluginManager*
constexpr auto WManager = "WWidgetManager.widgetManager"; ///< WWidgetManager*
constexpr auto Config = "WConfigDocument.configManager";  ///< we::config::WConfig*
constexpr auto Path = "WPath.pathManager";                ///< WPath*
constexpr auto ServiceRegistry =
    "WServiceRegistry.serviceRegistry"; ///< WServiceRegistry*
constexpr auto PluginLoader =
    "WPluginLoader.pluginLoader"; ///< WPluginLoader*
constexpr auto InstanceGuard  =
    "WInstanceGuard.instanceGuard"; ///< WInstanceGuard*
constexpr auto UrlScheme =
    "WUrlScheme.urlScheme"; ///< WUrlScheme*
constexpr auto LocalServer =
    "WLocalServer.localServer"; ///< WLocalServer*
} // namespace Public

} // namespace Consts

// Forward declarations of all framework classes

namespace config {
class WConfig;
} // namespace config

class LightWidget;
class ShellRunnable;
class WE;
class WEBase;
class WEBaseData;
class WEClass;
struct WEvent;
struct WMessage;
class WMetaDocument;
class WPlugin;
class WPath;
class WPluginConfigManager;
class WPluginConfigWidget;
class WPluginLoader;
class WPluginManager;
class WPluginMetaSchema;
class WPluginPackager;
class WPluginScanner;
struct WPluginTreeNode;
class WPluginWatcher;
class WInstanceGuard;
class WUrlScheme;
class WLocalServer;
class WServiceRegistry;
class WServiceProxy;
class WShellExecute;
class WVirtualPlugin;
class WWidgetManager;
using WWidget = QObject;
template <class T> class WMetaData;

} // namespace we

/**
 * @brief Obtains a pointer to a member function.
 * @param func  The member function.
 * @return A void* pointing to the function.
 *
 * @warning This function is provided **for testing purposes only**.
 *          It uses a union to convert a member function pointer to a void*,
 *          which is **not portable** and may break across compilers or
 *          calling conventions.
 */
template <typename funcType> void *getMemberAddr(funcType func) {
    union {
        void *pv;
        funcType pfn;
    } u;
    u.pfn = func;
    return u.pv;
}

#endif // WEDEF_H