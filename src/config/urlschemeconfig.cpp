/**
 * @file urlschemeconfig.cpp
 * @brief Implementation of the instance URL scheme config editor.
 *
 * @author howdy213
 * @date 2026-09-25
 * @version 1.0.1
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
#include "WECore/config/urlschemeconfig.h"

#include "WECore/config/WConfig.h"
#include "WECore/config/WCoreSettings.h"
#include "WECore/system/wurlscheme.h"
#include "WECore/we/we.h"
#include "WECore/we/webase.h"
#include "WECore/we/weclass.h"

#include <QCoreApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>

namespace {

constexpr auto kPortTypeName = "we-url-port";

/// Extracts the number from "we-12345" (or a plain number); 0 when malformed.
int portFromStored(const QString &text) {
    static const QRegularExpression pattern(
        QStringLiteral("^(?:we-)?(\\d{5})$"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch match = pattern.match(text.trimmed());
    return match.hasMatch() ? match.captured(1).toInt() : 0;
}

we::WUrlScheme *liveUrlScheme() {
    if (!we::WE::inst() || !we::WE::inst()->getWEClass())
        return nullptr;
    return we::WE::inst()->getWEClass()->urlScheme();
}

we::config::WConfig *liveConfig() {
    if (!we::WE::inst() || !we::WE::inst()->getWEClass())
        return nullptr;
    return we::WE::inst()->getWEClass()->configManager();
}

} // namespace

UrlSchemePortEditor::UrlSchemePortEditor(QWidget *parent) : QWidget(parent) {
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);

    auto *editors = new QHBoxLayout;
    editors->setContentsMargins(0, 0, 0, 0);
    editors->setSpacing(8);

    m_spin = new QSpinBox(this);
    m_spin->setRange(10000, 65535);
    m_spin->setPrefix(QStringLiteral("we-"));
    m_spin->setFixedWidth(128);
    // Do not fire on every keystroke, otherwise each digit opens a confirmation.
    m_spin->setKeyboardTracking(false);
    m_spin->setToolTip(tr("Five digits, also used as the local HTTP port of this "
                          "instance. Each instance needs a different number."));
    editors->addWidget(m_spin);

    m_alias = new QLineEdit(this);
    m_alias->setPlaceholderText(tr("Alias, e.g. custom (optional)"));
    m_alias->setClearButtonEnabled(true);
    m_alias->setToolTip(tr("The same instance can be reached with this scheme."));
    editors->addWidget(m_alias, 1);
    layout->addLayout(editors);

    m_warning = new QLabel(this);
    m_warning->setStyleSheet(QStringLiteral("color:#C42B1C;font-size:12px;"));
    m_warning->setWordWrap(true);
    m_warning->setVisible(false);
    layout->addWidget(m_warning);

    connect(m_spin, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [this](int port) {
                m_pendingSchemePort = port;
                requestSchemeConfirmation();
                validate();
                emit valueEdited();
            });
    connect(m_alias, &QLineEdit::textEdited, this, [this]() {
        applyAlias();
        validate();
        emit valueEdited();
    });

    loadAlias();
    validate();
}

QVariant UrlSchemePortEditor::editValue() const {
    return QVariant(m_spin->value());
}

void UrlSchemePortEditor::setEditValue(const QVariant &value) {
    int port = value.toInt();
    // Without a stored value show the running instance number instead of 0.
    if (port <= 0) {
        if (auto *urlScheme = liveUrlScheme())
            port = portFromStored(urlScheme->instanceScheme());
    }
    const QSignalBlocker blocker(m_spin);
    if (port > 0)
        m_spin->setValue(port);
    loadAlias();
    validate();
}

void UrlSchemePortEditor::loadAlias() {
    QString alias;
    if (auto *config = liveConfig()) {
        const QString key =
            we::config::WCoreSettings::path(we::Consts::Config::CustomUrlScheme);
        alias = config->getTemporaryValue(key).toString();
        if (alias.isEmpty())
            alias = config->value(key).toString();
    }
    const QSignalBlocker blocker(m_alias);
    m_alias->setText(alias.trimmed());
}

void UrlSchemePortEditor::applyAlias() {
    if (auto *config = liveConfig()) {
        config->setTemporaryValue(
            we::config::WCoreSettings::path(we::Consts::Config::CustomUrlScheme),
            m_alias->text().trimmed());
    }
}

void UrlSchemePortEditor::requestSchemeConfirmation() {
    if (m_confirmationScheduled)
        return;
    m_confirmationScheduled = true;
    QTimer::singleShot(0, this, &UrlSchemePortEditor::runSchemeConfirmation);
}

void UrlSchemePortEditor::runSchemeConfirmation() {
    m_confirmationScheduled = false;
    // Do not stack a second dialog; re-check the latest value once it closes.
    if (m_confirming)
        return;

    const int port = m_pendingSchemePort;
    if (port <= 0)
        return;

    m_confirming = true;
    const bool accepted = confirmSchemeChange(port);
    m_confirming = false;

    if (!accepted) {
        // Restore the current instance number so no rejected value stays behind.
        if (auto *urlScheme = liveUrlScheme()) {
            const int currentPort = portFromStored(urlScheme->instanceScheme());
            if (currentPort > 0) {
                const QSignalBlocker blocker(m_spin);
                m_spin->setValue(currentPort);
            }
        }
        validate();
        emit valueEdited();
        return;
    }

    // The user changed the value while the dialog was open: confirm again.
    if (m_spin->value() != port) {
        m_pendingSchemePort = m_spin->value();
        requestSchemeConfirmation();
    }
}

bool UrlSchemePortEditor::confirmSchemeChange(int port) {
    auto *urlScheme = liveUrlScheme();
    if (!urlScheme)
        return true;

    const QString candidate = QStringLiteral("we-%1").arg(port);
    // Nothing to warn about when the scheme equals the running instance.
    if (candidate.compare(urlScheme->instanceScheme(), Qt::CaseInsensitive) == 0)
        return true;

    const auto ret = QMessageBox::warning(
        this, tr("Change instance scheme"),
        tr("The instance scheme will change from %1 to %2.\n\n"
           "Existing we-xxxxx:// shortcuts, links and external calls will stop "
           "working and have to be recreated with the new scheme.\n\n"
           "The change is stored as a temporary value first. Change it anyway?")
            .arg(urlScheme->instanceScheme(), candidate),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    return ret == QMessageBox::Yes;
}

void UrlSchemePortEditor::validate() {
    QStringList warnings;

    const int port = m_spin->value();
    if (auto *urlScheme = liveUrlScheme()) {
        const QString candidate = QStringLiteral("we-%1").arg(port);
        // The running scheme is always usable: the local HTTP server owns it.
        if (candidate.compare(urlScheme->instanceScheme(),
                              Qt::CaseInsensitive) != 0) {
            if (!we::WUrlScheme::isPortAvailable(port)) {
                warnings << tr("Port %1 is already in use, choose another number.")
                                .arg(port);
            } else if (urlScheme->pluginSchemes().contains(
                           candidate.toLower())) {
                warnings << tr("Scheme %1 is already used by a plugin.")
                                .arg(candidate);
            }
        }
    }

    const QString alias = m_alias->text().trimmed();
    if (!alias.isEmpty()) {
        if (auto *urlScheme = liveUrlScheme()) {
            QString error;
            if (!urlScheme->isSchemeAvailable(alias, &error))
                warnings << error;
        } else if (!we::WUrlScheme::isValidSchemeName(alias)) {
            warnings << tr("The scheme name may only contain letters, digits, "
                           "+, - and . and must start with a letter.");
        }
    }

    m_warning->setText(warnings.join(QStringLiteral("\n")));
    m_warning->setVisible(!warnings.isEmpty());
}

void registerUrlSchemeConfigTypes() {
    auto &registry = we::config::WConfigCustomTypeRegistry::instance();

    we::config::WConfigCustomType port;
    port.typeName = QString::fromLatin1(kPortTypeName);
    // The UI value is a number while persistence stays "we-12345", so old
    // configurations keep working unchanged.
    port.serialize = [](const QVariant &value) -> QVariant {
        // Accept callers that write "we-12345" directly (e.g. WUrlScheme).
        const QString text = value.toString().trimmed();
        if (text.startsWith(QStringLiteral("we-"), Qt::CaseInsensitive)) {
            const int number = text.mid(3).toInt();
            if (number < 10000 || number > 65535)
                return QVariant(QString());
            return QVariant(QStringLiteral("we-%1").arg(number));
        }
        const int number = value.toInt();
        if (number < 10000 || number > 65535)
            return QVariant(QString());
        return QVariant(QStringLiteral("we-%1").arg(number));
    };
    port.deserialize = [](const QVariant &value) -> QVariant {
        return QVariant(portFromStored(value.toString()));
    };
    port.defaultValue = 0;
    port.displayString = [](const QVariant &value) -> QString {
        const int number = value.toInt();
        return number > 0
                   ? QStringLiteral("we-%1").arg(number)
                   : QCoreApplication::translate("UrlSchemePortEditor",
                                                 "Not set");
    };
    port.editorFactory =
        [](QWidget *parent, we::config::WCustomEditorInterface **out) {
            auto *editor = new UrlSchemePortEditor(parent);
            if (out)
                *out = editor;
            return static_cast<QWidget *>(editor);
        };
    registry.registerType(port);
}
