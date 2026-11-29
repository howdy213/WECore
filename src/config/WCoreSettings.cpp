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
#include "WECore/config/WConfigItemInfo.h"
#include "WECore/config/WConfigTemplate.h"
#include "WECore/config/WConfigWidget.h"
#include "WECore/style/wstyle.h"
#include "WECore/we/we.h"
#include "WECore/we/webase.h"
#include "WECore/we/weclass.h"

#include <QDialog>
#include <QObject>
#include <QVariantMap>

namespace we::config {

using namespace we::Consts;

QString WCoreSettings::path(const char *key) {
    return QString::fromUtf8(Config::Basic) + QLatin1Char('/') +
           QString::fromLatin1(key);
}

void WCoreSettings::buildTemplate(WConfigTemplate &root) {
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
    // WStyle supplies the "Style" section template; it holds no config itself.
    style::WStyle::buildTemplate(root, Config::Style);
}

QDialog *WCoreSettings::createDialog(QWidget *parent) {
    // Named configManager: inside we::config the plain name "config" would
    // resolve to the enclosing namespace rather than to this local variable.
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
        configManager->setValue(
            QString::fromLatin1(Config::Style) + QLatin1Char('/') + it.key(),
            it.value());
    configManager->save();
    applyStyle(configManager);
}

void WCoreSettings::applyStyle(WConfig *config) {
    if (!config || !config->document())
        return;

    const QVariantMap values = config->valueMap(Config::Style);
    const QString name =
        values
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

} // namespace we::config
