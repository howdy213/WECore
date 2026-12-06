/**
 * @file WCoreSettings.cpp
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
#include "WECore/config/WCoreSettings.h"

#include "WECore/config/WConfig.h"
#include "WECore/config/WConfigDocument.h"
#include "WECore/config/WConfigGroupWidget.h"
#include "WECore/config/WConfigItemInfo.h"
#include "WECore/config/WConfigItemWidget.h"
#include "WECore/config/WConfigTemplate.h"
#include "WECore/config/WConfigViewer.h"
#include "WECore/config/WConfigWidget.h"
#include "WECore/style/wstyle.h"
#include "WECore/system/wautostart.h"
#include "WECore/we/we.h"
#include "WECore/we/webase.h"
#include "WECore/we/weclass.h"

#include <QDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QObject>
#include <QVariantMap>
#include <QWidget>

namespace we::config {

using namespace we::Consts;

namespace {
constexpr auto kAutoStartDir = "AutoStart";
constexpr auto kAutoStartModeKey = "Mode";
constexpr auto kAutoStartTaskKey = "TaskName";
constexpr auto kAutoStartRowGroupId = "autostart-row";
} // namespace

QString WCoreSettings::path(const char *key) {
    return QString::fromUtf8(Config::Basic) + QLatin1Char('/') +
           QString::fromLatin1(key);
}

void WCoreSettings::buildTemplate(WConfigTemplate &root) {
    // The Basic section is shared verbatim by the host settings and by any
    // plugin that runs on its own, so both show the same, complete set.
    root.addString(
        QString::fromUtf8(Config::Basic), Config::DefaultMain,
        WConfigItemInfo()
            .defaultValue(QString())
            .displayName(QObject::tr("Local id of the main widget")));
    root.addSelect(
        QString::fromUtf8(Config::Basic), Config::Language,
        WConfigItemInfo()
            .defaultValue("zh_CN")
            .displayName(QObject::tr("UI language"))
            .description(QObject::tr("Takes effect after a restart"))
            .options(QStringList() << "zh_CN" << "en_US")
            .property(Property::RestartRequired));
    root.addDouble(
        QString::fromUtf8(Config::Basic), Config::Scale,
        WConfigItemInfo()
            .defaultValue(1.0)
            .decimalPlaces(1)
            .displayName(QObject::tr("Scale"))
            .description(QObject::tr("Takes effect after a restart"))
            .property(Property::RestartRequired));
    root.addInt(
        QString::fromUtf8(Config::Basic), Config::Font,
        WConfigItemInfo()
            .defaultValue(96)
            .displayName(QObject::tr("Font scaling"))
            .description(QObject::tr("Takes effect after a restart"))
            .property(Property::RestartRequired));
    root.addCustom(
        QString::fromUtf8(Config::Basic), Config::UrlScheme,
        WConfigItemInfo()
            .displayName(QObject::tr("Instance URL scheme / alias"))
            .description(QObject::tr(
                "Five digit number, also the local HTTP port. The alias opens "
                "the same instance."))
            .defaultItem(QStringLiteral("we-url-port"))
            .defaultValue(0));
    // Directory titles are translated here so the tree is localized even though
    // the path segments stay stable in the stored configuration.
    root.setViewerMeta(QString::fromUtf8(Config::Basic), QObject::tr("Basic"),
                       QObject::tr("General application settings"));
    // WStyle supplies the "Style" section template; it holds no config itself.
    style::WStyle::buildTemplate(root, Config::Style);
    // Start-at-login:
    // 1. Mode is a Select (Off/User/Admin).
    // 2. TaskName is a Label (read-only), showing the actual task name generated
    // by WAutostart.
    root.addSelect(
        QString::fromLatin1(kAutoStartDir), kAutoStartModeKey,
        WConfigItemInfo()
            .defaultValue(QStringLiteral("Off"))
            .displayName(QObject::tr("Start at login"))
            .description(QObject::tr(
                "Registers this program in Windows Task Scheduler so it starts "
                "when the user logs on. \"Admin\" runs it elevated and "
                "asks for consent when the setting is applied. Task name: ") + WAutostart::taskName())
            .options(QStringList()
                     << QStringLiteral("Off") << QStringLiteral("User")
                                   << QStringLiteral("Admin")));
    root.setViewerMeta(QString::fromLatin1(kAutoStartDir),
                       QObject::tr("Auto start"),
                       QObject::tr("Controls whether the program starts when "
                                   "the user logs on"));
}

QDialog *WCoreSettings::createDialog(QWidget *parent) {
    auto *configManager =
        we::WE::inst() ? we::WE::inst()->getWEClass()->configManager() : nullptr;
    if (!configManager)
        return nullptr;

    auto *dialog = new WConfigWidget(configManager, parent);
    // Delete on close: destroying the dialog releases the root viewer lock,
    // otherwise the lock count would grow every time it is opened.
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(QObject::tr("Settings"));
    dialog->resize(760, 560);

    // A successful save may have changed the appearance: re-read the Style
    // section and apply it right away.
    QObject::connect(dialog, &QDialog::accepted, dialog,
                     [configManager]() { applyStyle(configManager); });
    return dialog;
}
bool WCoreSettings::showDialog(QWidget *parent) {
    QDialog *dialog = createDialog(parent);
    if (!dialog)
        return false;
    dialog->show();
    return true;
}

void WCoreSettings::syncToHost(WConfig *source) {
    auto *configManager =
        we::WE::inst() ? we::WE::inst()->getWEClass()->configManager() : nullptr;
    if (!configManager || !source || source == configManager)
        return;

    const char *keys[] = {Config::Language, Config::Scale, Config::Font};
    for (const char *key : keys) {
        const QString path = WCoreSettings::path(key);
        if (source->contains(path))
            configManager->setValue(path, source->value(path));
    }
    const QVariantMap style = source->valueMap(Config::Style);
    for (auto it = style.cbegin(); it != style.cend(); ++it)
        configManager->setValue(QString::fromLatin1(Config::Style) +
                                    QLatin1Char('/') + it.key(),
                                it.value());

    // A plugin started on its own also builds the AutoStart section. Copy it to
    // the host configuration and refresh the scheduled task only when it changed,
    // so saving unrelated settings never re-triggers elevation.
    const QString autoStartPath = QString::fromLatin1(kAutoStartDir) +
                                  QLatin1Char('/') +
                                  QString::fromLatin1(kAutoStartModeKey);
    const QVariant sourceAutoStart = source->value(autoStartPath);
    const QString previousAutoStart =
        configManager->value(autoStartPath, QStringLiteral("Off")).toString();
    if (sourceAutoStart.isValid())
        configManager->setValue(autoStartPath, sourceAutoStart);

    configManager->save();
    applyStyle(configManager);

    if (sourceAutoStart.isValid() &&
        configManager->value(autoStartPath, QStringLiteral("Off")).toString() !=
                                         previousAutoStart)
        applyAutoStart(configManager);
}

void WCoreSettings::applyStyle(WConfig *config) {
    if (!config || !config->document())
        return;

    const QVariantMap values = config->valueMap(Config::Style);
    const QString name = values
                             .value(QString::fromLatin1(style::KeyStyleName),
                                    QString::fromLatin1(style::StyleDefault))
                             .toString();
    style::WStyle *style = style::WStyle::create(name);
    // The configured style is unavailable, for instance because the style plugin
    // it comes from is not installed: fall back to the default look.
    if (!style)
        style = style::WStyle::create(QString::fromLatin1(style::StyleDefault));
    if (style)
        style->applyFromValues(values);
}

bool WCoreSettings::applyAutoStart(WConfig *config, QWidget *parent) {
    if (!config)
        return false;

    const QString path = QString::fromLatin1(kAutoStartDir) + QLatin1Char('/') +
                         QString::fromLatin1(kAutoStartModeKey);
    const QString previous =
        config->value(path, QStringLiteral("Off")).toString();
    const WAutostart::Mode mode = WAutostart::modeFromString(previous);

    QString error;
    if (WAutostart::apply(mode, &error))
        return true;

    QMessageBox::warning(parent, QObject::tr("Start at login"), error);
    // Keep the stored value consistent with the task that is actually registered:
    // restore the previous choice (None when the task does not exist).
    const QString fallback =
        WAutostart::taskExists() ? previous : QStringLiteral("Off");
    config->setValue(path, fallback);
    config->save();
    return false;
}

} // namespace we::config
