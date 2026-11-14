/**
 * @file wshortcut.cpp
 * @brief Implementation of .lnk shortcut creation.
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
#include "WECore/utils/wshortcut.h"

#include "WECore/utils/wpath.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QObject>
#include <QUrl>

#ifdef Q_OS_WIN
#include <Windows.h>
#include <objbase.h>
#include <shlobj.h>
#endif

namespace we {

#ifdef Q_OS_WIN
namespace {

/// Releases a COM interface pointer on scope exit.
template <typename T> class ComPtr {
public:
    ComPtr() = default;
    ~ComPtr() {
        if (ptr)
            ptr->Release();
    }
    T *ptr = nullptr;
};

} // namespace
#endif

bool WShortcut::createLink(const QString &lnkPath, const QString &target,
                           const QString &arguments, const QString &workDir,
                           const QString &description, const QString &iconPath,
                           int iconIndex, QString *error) {
#ifdef Q_OS_WIN
    if (lnkPath.isEmpty() || target.isEmpty()) {
        if (error)
            *error = QObject::tr("A shortcut path and a target are required.");
        return false;
    }

    bool comInitialized = false;
    const HRESULT initResult = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (initResult == S_OK || initResult == S_FALSE)
        comInitialized = true;
    else if (initResult != RPC_E_CHANGED_MODE) {
        if (error)
            *error = QObject::tr("COM could not be initialized (0x%1).")
                         .arg(static_cast<qulonglong>(initResult), 0, 16);
        return false;
    }

    auto finish = [&](bool ok, const QString &message) {
        if (comInitialized)
            CoUninitialize();
        if (!ok && error)
            *error = message;
        return ok;
    };

    ComPtr<IShellLinkW> link;
    HRESULT hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_IShellLinkW,
                                  reinterpret_cast<void **>(&link.ptr));
    if (FAILED(hr))
        return finish(false, QObject::tr("Cannot create the shell link object."));

    link.ptr->SetPath(target.toStdWString().c_str());
    if (!arguments.isEmpty())
        link.ptr->SetArguments(arguments.toStdWString().c_str());
    if (!workDir.isEmpty())
        link.ptr->SetWorkingDirectory(workDir.toStdWString().c_str());
    if (!description.isEmpty())
        link.ptr->SetDescription(description.toStdWString().c_str());
    if (!iconPath.isEmpty())
        link.ptr->SetIconLocation(iconPath.toStdWString().c_str(), iconIndex);

    ComPtr<IPersistFile> file;
    hr = link.ptr->QueryInterface(IID_IPersistFile,
                                  reinterpret_cast<void **>(&file.ptr));
    if (FAILED(hr))
        return finish(false, QObject::tr("Cannot persist the shell link."));

    QDir().mkpath(QFileInfo(lnkPath).absolutePath());
    hr = file.ptr->Save(lnkPath.toStdWString().c_str(), TRUE);
    if (FAILED(hr))
        return finish(false, QObject::tr("Cannot write \"%1\".").arg(lnkPath));
    return finish(true, QString());
#else
    Q_UNUSED(lnkPath);
    Q_UNUSED(target);
    Q_UNUSED(arguments);
    Q_UNUSED(workDir);
    Q_UNUSED(description);
    Q_UNUSED(iconPath);
    Q_UNUSED(iconIndex);
    if (error)
        *error = QObject::tr("Creating shortcuts is only implemented on Windows.");
    return false;
#endif
}

bool WShortcut::createUrlLink(const QString &lnkPath, const QUrl &url,
                              const QString &description,
                              const QString &iconPath, int iconIndex,
                              QString *error) {
    const QString exe = WPath().getModulePath();
    const QString workDir = WPath().getModuleFolder();
    return createLink(lnkPath, exe, url.toString(QUrl::FullyEncoded), workDir,
                      description, iconPath.isEmpty() ? exe : iconPath,
                      iconIndex, error);
}

bool WShortcut::createInternetShortcut(const QString &urlPath, const QUrl &url,
                                       const QString &iconPath, int iconIndex,
                                       QString *error) {
    if (urlPath.isEmpty() || !url.isValid()) {
        if (error)
            *error = QObject::tr(
                "A shortcut path and a valid URL are required.");
        return false;
    }

    QDir().mkpath(QFileInfo(urlPath).absolutePath());
    QFile file(urlPath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error)
            *error = QObject::tr("Cannot write \"%1\".").arg(urlPath);
        return false;
    }

    QString content = QStringLiteral("[InternetShortcut]\r\nURL=") +
                      url.toString(QUrl::FullyEncoded) + QStringLiteral("\r\n");
    if (!iconPath.isEmpty()) {
        content += QStringLiteral("IconFile=") +
                   QDir::toNativeSeparators(iconPath) +
                   QStringLiteral("\r\nIconIndex=%1\r\n").arg(iconIndex);
    }
    // Explorer parses .url files with the system local encoding; writing UTF-8
    // would break paths that contain non-ASCII characters.
    file.write(content.toLocal8Bit());
    file.close();
    return true;
}

} // namespace we
