/**
 * @file wpluginmetaschema.h
 * @brief Enumerated schema of plugin metadata keys.
 *
 * Describes every plugin metadata key the framework knows: its user friendly
 * name, type, default value and editing policy. A metadata editor renders one
 * control per field, so a key that is absent from a plugin's JSON is still
 * shown (with its default) instead of being hidden. Plugins may register
 * fields of their own to expose their settings the same way.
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
#ifndef WPLUGINMETASCHEMA_H
#define WPLUGINMETASCHEMA_H

#include <QList>
#include <QString>
#include <QStringList>
#include <QVariant>

#include "WECore/def/wedef.h"

namespace we {

/// Value type of a metadata field; selects the editor control.
enum class WPluginMetaType {
    String,     ///< Single line text.
    Text,       ///< Multi line text.
    Bool,       ///< Checkbox.
    Int,        ///< Integer spin box.
    Double,     ///< Double spin box.
    StringList, ///< Editable list of strings.
    Path,       ///< File system path.
    Enum        ///< One of the values listed in WPluginMetaField::options.
};

/// Description of a single plugin metadata key.
struct WPluginMetaField {
    QString key;                  ///< Metadata key, e.g. "MainWidget".
    QString displayName;          ///< User friendly name shown in the editor.
    QString description;          ///< Tooltip / help text.
    WPluginMetaType type = WPluginMetaType::String;
    QVariant defaultValue;        ///< Value used when the key is absent.
    QStringList options;          ///< Allowed values for WPluginMetaType::Enum.
    bool restartRequired = false; ///< Change takes effect after a restart.
    bool readOnly = false;        ///< Managed by the framework; shown but locked.
    bool advanced = false;        ///< Only shown in the advanced section.
    int order = 0;                ///< Sort key; lower values come first.
};

/**
 * @brief Registry of the known plugin metadata keys.
 *
 * Not thread-safe. The framework registers the built-in keys on first access;
 * plugins may add their own through registerField().
 */
class WE_EXPORT WPluginMetaSchema {
    Q_DISABLE_COPY(WPluginMetaSchema)

public:
    /// Global instance; the built-in keys are registered on first call.
    static WPluginMetaSchema *instance();

    /// Adds or replaces the field described by @p field (matched by key).
    void registerField(const WPluginMetaField &field);

    /// Whether a field with @p key is registered.
    bool contains(const QString &key) const;

    /// Field for @p key, or a default-constructed field when unknown.
    WPluginMetaField field(const QString &key) const;

    /// All registered fields, sorted by order then key.
    QList<WPluginMetaField> fields() const;

private:
    WPluginMetaSchema();
    ~WPluginMetaSchema();
    void registerBuiltins();

    struct Private;
    Private *d = nullptr;
};

} // namespace we

#endif // WPLUGINMETASCHEMA_H
