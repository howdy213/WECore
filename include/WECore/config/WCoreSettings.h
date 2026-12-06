/**
 * @file WCoreSettings.h
 * @brief Reusable WECore base settings: template builder and dialog.
 * @author howdy213
 * @date 2026-11-15
 * @version 1.0.0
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
#ifndef WCORESETTINGS_H
#define WCORESETTINGS_H

#include "WECore/def/wedef.h"

class QDialog;
class QWidget;

namespace we::config {

class WConfig;
class WConfigTemplate;
class WConfigWidget;

/**
 * @brief Encapsulates the framework-level settings the way WStyle does.
 *
 * A host builds the base entries into its own root template through
 * buildTemplate(); any plugin that becomes the main widget can then open the
 * shared settings dialog with showDialog() without duplicating the code the
 * ClassSuite host used to keep in main.cpp.
 */
class WE_EXPORT WCoreSettings {
public:
    /// Adds the framework-level entries (Language / Scale / Font / Style) to
    /// @p root. The Style section itself is contributed by WStyle.
    static void buildTemplate(WConfigTemplate &root);

    /// Absolute config path of a base-setting @p key, i.e.
    /// "BasicSettings/<key>". Use it for every read/write of the base settings.
    static QString path(const char *key);

    /// Creates the shared settings dialog for the global config, or nullptr when
    /// the framework has no config manager. The caller owns the dialog, and it
    /// deletes itself on close.
    static QDialog *createDialog(QWidget *parent = nullptr);

    /// Creates and shows the shared settings dialog; false when it is unavailable.
    static bool showDialog(QWidget *parent = nullptr);

    /// Copies the base settings and the "Style" section of @p source into the
    /// global config, saves it and applies the style. Call it after a plugin that
    /// acts as the main widget saved a settings template built with
    /// buildTemplate(), so those values also drive the next startup.
    static void syncToHost(WConfig *source);

    /// Re-reads the Style section of @p config and applies it to the application.
    static void applyStyle(WConfig *config);

    /// Applies the start-at-login choice stored in @p config to the Windows Task
    /// Scheduler. When it fails, a warning owned by @p parent is shown and the
    /// stored value is reverted, so the setting keeps matching the real task.
    /// Returns false when the value had to be reverted.
    static bool applyAutoStart(WConfig *config, QWidget *parent = nullptr);

    /// Applies the instance URL scheme and the alias stored in @p config to the
    /// running URL dispatcher, so a change made in a settings page takes effect
    /// without a restart. Confirms the new values in a message box owned by
    /// @p parent and reports (then reverts) a value that cannot be used.
    /// Returns false when something had to be reverted.
    static bool applyUrlSchemeSettings(WConfig *config,
                                       QWidget *parent = nullptr);
};

} // namespace we::config

#endif // WCORESETTINGS_H
