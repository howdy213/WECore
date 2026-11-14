/**
 * @file wshortcut.h
 * @brief Creation of Windows .lnk shortcuts.
 *
 * A shortcut created here points at this executable and passes a URL as its
 * argument, so opening it behaves exactly like opening the custom protocol
 * link: a running instance receives the URL through the single-instance
 * forwarding path, a fresh instance receives it at start-up.
 *
 * @author howdy213
 * @date 2026-10-31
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
#ifndef WSHORTCUT_H
#define WSHORTCUT_H

#include <QString>

#include "WECore/def/wedef.h"

class QUrl;

namespace we {

/**
 * @brief Creates .lnk files through the Windows shell link interface.
 */
class WE_EXPORT WShortcut
{
public:
    /**
     * @brief Creates a shortcut that runs @p target with @p arguments.
     * @param lnkPath Full path of the .lnk file to write.
     * @param target Program the shortcut starts.
     * @param arguments Command line arguments, empty for none.
     * @param workDir Working directory, empty for the default.
     * @param description Tooltip of the shortcut, empty for none.
     * @param iconPath File the icon is taken from, empty for the target's.
     * @param iconIndex Zero-based icon index inside @p iconPath.
     * @param error Receives the reason on failure.
     * @return Whether the shortcut was written.
     */
    static bool createLink(const QString &lnkPath, const QString &target,
                           const QString &arguments = QString(),
                           const QString &workDir = QString(),
                           const QString &description = QString(),
                           const QString &iconPath = QString(), int iconIndex = 0,
                           QString *error = nullptr);

    /**
     * @brief Creates a shortcut that opens @p url through this application.
     *
     * The target is the current executable and the URL is passed as its
     * argument, so the shortcut needs no protocol registration to work.
     * @param iconPath File the icon is taken from, empty for the executable's.
     * @param iconIndex Zero-based icon index inside @p iconPath.
     */
    static bool createUrlLink(const QString &lnkPath, const QUrl &url,
                              const QString &description = QString(),
                              const QString &iconPath = QString(),
                              int iconIndex = 0, QString *error = nullptr);

    /**
     * @brief Creates an Internet shortcut (.url) that opens @p url.
     *
     * The file is a plain INI document understood by the Windows shell, so it
     * works without any extra component. It is written with the system local
     * 8-bit encoding, matching what Explorer expects.
     * @param iconPath File the icon is taken from, empty for the default.
     * @param iconIndex Zero-based icon index inside @p iconPath.
     */
    static bool createInternetShortcut(const QString &urlPath, const QUrl &url,
                                       const QString &iconPath = QString(),
                                       int iconIndex = 0,
                                       QString *error = nullptr);
};

} // namespace we

#endif // WSHORTCUT_H
