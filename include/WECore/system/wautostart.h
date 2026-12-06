/**
 * @file wautostart.h
 * @brief Windows start-at-login support backed by Task Scheduler.
 *
 * @author howdy213
 * @date 2026-11-28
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
#ifndef WAUTOSTART_H
#define WAUTOSTART_H

#include "WECore/def/wedef.h"

#include <QString>

namespace we {

/**
 * @brief Registers the running application to start at user logon.
 *
 * The task is created through schtasks.exe so the same mechanism works with or
 * without administrator rights: "user" runs with the current user's privileges,
 * "administrator" runs elevated (the operating system asks for consent).
 */
class WE_EXPORT WAutostart {
public:
    enum class Mode { Off, User, Administrator };

    /// Stable configuration value of @p mode ("off", "user", "admin").
    static QString modeToString(Mode mode);

    /// Parses a configuration value; unknown values fall back to Off.
    static Mode modeFromString(const QString &value);

    /// Whether the start-at-login task currently exists.
    static bool taskExists();

    /// Creates (or removes, for Mode::Off) the task for the current executable.
    /// @param error Receives a human readable reason when this returns false.
    static bool apply(Mode mode, QString *error = nullptr);

    /// Name of the scheduled task: the first six hex digits of the host
    /// executable's absolute path, suffixed with "-Autostart". It stays identical
    /// across versions of the same installation, so upgrades keep finding the
    /// existing entry, while different installations get their own task.
    static QString taskName();

private:
    WAutostart() = delete;
};

} // namespace we

#endif // WAUTOSTART_H
