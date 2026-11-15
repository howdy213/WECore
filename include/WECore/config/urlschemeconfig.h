/**
 * @file urlschemeconfig.h
 * @brief Config editor for the instance URL scheme: port and alias in one row.
 * @details Moved here from the ClassSuite shell so every host gets the same
 * editor, and so its texts go through the WECore translation catalogue.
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
#ifndef URLSCHEMECONFIG_H
#define URLSCHEMECONFIG_H

#include "WECore/config/WConfigCustomType.h"
#include "WECore/def/wedef.h"

#include <QWidget>

class QLabel;
class QLineEdit;
class QSpinBox;

/// Port + alias editor: we-<10000..65535>, the alias points at the same instance.
class WE_EXPORT UrlSchemePortEditor : public QWidget,
                                      public we::config::WCustomEditorInterface {
    Q_OBJECT
public:
    explicit UrlSchemePortEditor(QWidget *parent = nullptr);

    QVariant editValue() const override;
    void setEditValue(const QVariant &value) override;

signals:
    void valueEdited();

private:
    void loadAlias();
    void applyAlias();
    void validate();
    // Warns when the port differs from the running instance; false means the user
    // cancelled the change.
    bool confirmSchemeChange(int port);
    // Defers the confirmation dialog until the input event has been processed, so
    // no modal loop runs inside the QSpinBox commit path.
    void requestSchemeConfirmation();
    void runSchemeConfirmation();

    QSpinBox *m_spin = nullptr;
    QLineEdit *m_alias = nullptr;
    QLabel *m_warning = nullptr;
    int m_pendingSchemePort = 0;
    bool m_confirmationScheduled = false;
    bool m_confirming = false;
};

/// Registers the "we-url-port" config type.
void registerUrlSchemeConfigTypes();

#endif // URLSCHEMECONFIG_H
