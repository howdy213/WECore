/**
 * @file wpluginmetaschema.cpp
 * @brief Implementation of WPluginMetaSchema.
 *
 * @author howdy213
 * @date 2026-10-10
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
#include "WECore/plugin/wpluginmetaschema.h"

#include <QCoreApplication>
#include <QHash>

#include "WECore/def/wedef.h"

namespace we {

using namespace Consts;

/// Translation helper: the class is not a QObject, so it translates explicitly.
static QString metaTr(const char *text) {
    return QCoreApplication::translate("WPluginMetaSchema", text);
}

struct WPluginMetaSchema::Private {
    QHash<QString, WPluginMetaField> fields;
};

WPluginMetaSchema *WPluginMetaSchema::instance() {
    static WPluginMetaSchema inst;
    return &inst;
}

WPluginMetaSchema::WPluginMetaSchema() : d(new Private) { registerBuiltins(); }

WPluginMetaSchema::~WPluginMetaSchema() { delete d; }

void WPluginMetaSchema::registerField(const WPluginMetaField &field) {
    if (field.key.isEmpty())
        return;
    d->fields.insert(field.key, field);
}

bool WPluginMetaSchema::contains(const QString &key) const {
    return d->fields.contains(key);
}

WPluginMetaField WPluginMetaSchema::field(const QString &key) const {
    return d->fields.value(key, WPluginMetaField{});
}

QList<WPluginMetaField> WPluginMetaSchema::fields() const {
    QList<WPluginMetaField> list = d->fields.values();
    std::sort(list.begin(), list.end(),
              [](const WPluginMetaField &a, const WPluginMetaField &b) {
                  if (a.order != b.order)
                      return a.order < b.order;
                  return a.key < b.key;
              });
    return list;
}

/// Registers the metadata keys the framework itself understands.
void WPluginMetaSchema::registerBuiltins() {
    int order = 0;
    auto add = [this, &order](const QString &key, const QString &name,
                              WPluginMetaType type, const QVariant &def,
                              const QString &desc = QString(),
                              bool readOnly = false, bool advanced = false) {
        WPluginMetaField f;
        f.key = key;
        f.displayName = name;
        f.description = desc;
        f.type = type;
        f.defaultValue = def;
        f.readOnly = readOnly;
        f.advanced = advanced;
        f.order = order++;
        registerField(f);
    };

    // Identity / read-only fields managed by the framework.
    add(Plugin::Name, metaTr("Name"), WPluginMetaType::String, QString(),
        metaTr("Display name; kept unique by the framework."));
    add(Plugin::Uuid, metaTr("Plugin UUID"), WPluginMetaType::String, QString(),
        metaTr("Fixed identifier declared in the plugin's embedded metadata."),
        true);
    add(Plugin::LocalUuid, metaTr("Instance UUID"), WPluginMetaType::String,
        QString(), metaTr("Identifier assigned by the framework."), true);
    add(Plugin::Version, metaTr("Version"), WPluginMetaType::String, QString());
    add(Plugin::Author, metaTr("Author"), WPluginMetaType::String, QString());
    add(Plugin::Desc, metaTr("Desc"), WPluginMetaType::Text, QString());
    add(Plugin::Date, metaTr("Date"), WPluginMetaType::String, QString(),
        QString(), true, true);
    add(Plugin::Type, metaTr("Backend"), WPluginMetaType::String, QString(),
        metaTr("Backend kind, e.g. \"dll\" or \"exe\"."), true, true);

    // Runtime switches.
    add(Plugin::Enabled, metaTr("Enabled"), WPluginMetaType::Bool, true,
        metaTr("Disabled plugins are neither loaded nor initialised."));
    add(Plugin::MainWidget, metaTr("Main widget plugin"), WPluginMetaType::Bool,
        false, metaTr("Declares that this plugin can act as the main widget."));
    add(Plugin::ActiveMainWidget, metaTr("Active main widget"),
        WPluginMetaType::Bool, false,
        metaTr("Set by the framework on the single elected main widget."), true);
    add(Plugin::Autorun, metaTr("Start automatically"), WPluginMetaType::Bool,
        false);
    add(Plugin::Admin, metaTr("Requires administrator"), WPluginMetaType::Bool,
        false);
    add(Plugin::TempDisabled, metaTr("Temporarily disabled"),
        WPluginMetaType::Bool, false,
        metaTr("Set automatically after repeated crashes; clear it to retry."));

    // Crash-recovery bookkeeping, maintained by the framework.
    add(Plugin::LoadGuard, metaTr("Load in progress"), WPluginMetaType::Bool,
        false,
        metaTr("Set while the plugin loads; a leftover value means the previous "
               "run died while loading it."),
        true, true);
    add(Plugin::CrashCount, metaTr("Crash count"), WPluginMetaType::Int, 0,
        metaTr("Consecutive crashes detected across runs."), true);
    add(Plugin::LastCrash, metaTr("Last crash"), WPluginMetaType::String,
        QString(), metaTr("Timestamp of the last detected crash."), true);

    // Loading / dependency configuration.
    add(Plugin::Init, metaTr("Init arguments"), WPluginMetaType::String,
        QString(), metaTr("Arguments passed to the plugin when it is loaded."));
    add(Plugin::Dependencies, metaTr("Dependencies (UUID)"),
        WPluginMetaType::StringList, QStringList(),
        metaTr("UUIDs of plugins that must be loaded first."));
    add(Plugin::Depends, metaTr("Dependencies (legacy)"),
        WPluginMetaType::StringList, QStringList(),
        metaTr("Legacy dependency list; UUID entries are preferred."), false,
        true);
    add(Plugin::DependsPath, metaTr("Dependency search paths"),
        WPluginMetaType::StringList, QStringList(), QString(), false, true);
    add(Plugin::OptionalDependencies, metaTr("Optional dependencies (UUID)"),
        WPluginMetaType::StringList, QStringList(),
        metaTr("UUIDs loaded in dependency order when present; a missing optional "
               "dependency never blocks loading."));

    // Package association (resolved by the scanner from the descriptor tree).
    add(Package::Name, metaTr("Package"), WPluginMetaType::String, QString(),
        metaTr("Name of the package that owns this plugin's storage."), false,
        true);
    add(Package::DataPath, metaTr("Package storage"), WPluginMetaType::Path,
        QString(), metaTr("Absolute storage root of the owning package."), true,
        true);

    // Paths.
    add(Plugin::RelativePath, metaTr("Relative path"), WPluginMetaType::Path,
        QString(), metaTr("Plugin binary path as written in the list file."));
    add(Plugin::Path, metaTr("Binary path"), WPluginMetaType::Path, QString(),
        QString(), true);
    add(Plugin::ConfigPath, metaTr("Config file"), WPluginMetaType::Path,
        QString(), QString(), true, true);
}

} // namespace we
