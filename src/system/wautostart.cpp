/**
 * @file wautostart.cpp
 * @brief Implementation of the Windows start-at-login support.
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
#include "WECore/system/wautostart.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QObject>
#include <QProcess>

#include <string>

#ifdef Q_OS_WIN
#include <windows.h>
#include <shellapi.h>
#endif

namespace we {

namespace {

#ifdef Q_OS_WIN
QString schTasksPath() {
    wchar_t dir[MAX_PATH] = {0};
    if (GetSystemDirectoryW(dir, MAX_PATH) > 0)
        return QString::fromWCharArray(dir) + QStringLiteral("\\schtasks.exe");
    return QStringLiteral("schtasks.exe");
}

struct RunResult {
    bool launched = false; // Process started (exit code may still be non-zero)
    bool canceled = false; // The user declined the elevation prompt
    int exitCode = -1;
    QString error;
};

// Runs schtasks through ShellExecuteEx; elevate asks for administrator rights.
RunResult runSchTasks(const QString &params, bool elevate) {
    RunResult result;
    const std::wstring file = schTasksPath().toStdWString();
    const std::wstring args = params.toStdWString();
    SHELLEXECUTEINFOW sei{};
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI;
    sei.lpVerb = elevate ? L"runas" : L"open";
    sei.lpFile = file.c_str();
    sei.lpParameters = args.c_str();
    sei.nShow = SW_HIDE;
    if (!ShellExecuteExW(&sei)) {
        const DWORD err = GetLastError();
        result.canceled = (err == ERROR_CANCELLED);
        result.error = result.canceled
                           ? QObject::tr("Administrator authorization canceled.")
                           : QObject::tr("Cannot start Task Scheduler (error %1).")
                                 .arg(err);
        return result;
    }
    result.launched = true;
    WaitForSingleObject(sei.hProcess, 60000);
    DWORD code = 1;
    GetExitCodeProcess(sei.hProcess, &code);
    CloseHandle(sei.hProcess);
    result.exitCode = static_cast<int>(code);
    return result;
}
#endif

} // namespace

QString WAutostart::taskName() {
    // Derive the name from the host executable path so separate installations (and
    // debug/release builds) never share or overwrite each other's scheduled task.
    const QString exe = QCoreApplication::applicationFilePath();
    const QString digest =
        QString::fromLatin1(QCryptographicHash::hash(exe.toUtf8(),
                                                    QCryptographicHash::Sha256)
                                .toHex()
                                .left(6));
    return digest + QStringLiteral("-Autostart");
}

QString WAutostart::modeToString(Mode mode) {
    switch (mode) {
    case Mode::User:
        return QStringLiteral("user");
    case Mode::Administrator:
        return QStringLiteral("admin");
    case Mode::Off:
        break;
    }
    return QStringLiteral("off");
}

WAutostart::Mode WAutostart::modeFromString(const QString &value) {
    if (value.compare(QStringLiteral("user"), Qt::CaseInsensitive) == 0)
        return Mode::User;
    if (value.compare(QStringLiteral("admin"), Qt::CaseInsensitive) == 0)
        return Mode::Administrator;
    return Mode::Off;
}

bool WAutostart::taskExists() {
#ifdef Q_OS_WIN
    QProcess query;
    query.setProgram(schTasksPath());
    query.setArguments({QStringLiteral("/Query"), QStringLiteral("/TN"),
                        taskName()});
    query.start();
    if (!query.waitForFinished(15000)) {
        query.kill();
        query.waitForFinished(1000);
        return false;
    }
    return query.exitCode() == 0;
#else
    return false;
#endif
}

bool WAutostart::apply(Mode mode, QString *error) {
#ifdef Q_OS_WIN
    const QString exe =
        QDir::toNativeSeparators(QCoreApplication::applicationFilePath());

    if (mode == Mode::Off) {
        if (!taskExists())
            return true;
        const QString params = QStringLiteral("/Delete /TN \"%1\" /F")
                                   .arg(taskName());
        const RunResult normal = runSchTasks(params, false);
        if (normal.launched && normal.exitCode == 0)
            return true;
        const RunResult privileged = runSchTasks(params, true);
        if (privileged.launched && privileged.exitCode == 0)
            return true;
        if (error) {
            if (!privileged.launched)
                *error = privileged.error;
            else
                *error = QObject::tr("Cannot delete the scheduled task (exit code %1).")
                             .arg(privileged.exitCode);
        }
        return false;
    }

    const bool highest = (mode == Mode::Administrator);
    // /TR carries its own quotes so Task Scheduler keeps the full path intact.
    const QString params =
        QStringLiteral("/Create /TN \"%1\" /TR \"%2\" /SC ONLOGON /RL %3 /F")
            .arg(taskName(), exe,
                 highest ? QStringLiteral("HIGHEST") : QStringLiteral("LIMITED"));

    if (!highest) {
        const RunResult normal = runSchTasks(params, false);
        if (normal.launched && normal.exitCode == 0)
            return true;
    }
    const RunResult privileged = runSchTasks(params, true);
    if (privileged.launched && privileged.exitCode == 0)
        return true;
    if (error) {
        if (!privileged.launched)
            *error = privileged.error;
        else
            *error = QObject::tr("Cannot create the scheduled task (exit code %1).")
                         .arg(privileged.exitCode);
    }
    return false;
#else
    Q_UNUSED(mode);
    if (error)
        *error = QObject::tr("Start at login is only supported on Windows.");
    return false;
#endif
}

} // namespace we
