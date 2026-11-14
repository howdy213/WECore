/**
 * @file wskystyle.h
 * @brief Built-in style sheet "Sky", with a light and a dark theme.
 *
 * @author howdy213
 * @date 2026-11-14
 * @version 3.0.0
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
#ifndef WSKYSTYLE_H
#define WSKYSTYLE_H

#include "WECore/style/wstyle.h"

namespace we::style {

/**
 * @brief Paints the application with the "Sky" look.
 *
 * The window background, the white rounded cards and the blue accent are shared
 * by both themes; only the color set differs. "light" keeps the bright #F3F3F3
 * window with white cards, "dark" uses a blue-tinted dark window with darker
 * cards and a brighter accent, so the same layout stays readable.
 *
 * A style file replaces the sheet completely, while a theme file is appended to
 * it in order to override single rules. Both also apply to the dark theme.
 */
class WE_EXPORT WSkyStyle : public WStyle {
    Q_OBJECT
public:
    explicit WSkyStyle(QObject *parent = nullptr);
    ~WSkyStyle() override;

    QString styleName() const override;
    QStringList themes() const override;
    QString theme() const override;
    bool apply() override;
    bool setTheme(const QString &theme) override;

    /// Themes this implementation can be switched to (light/dark).
    /// WStyle::buildTemplate() asks for them before any instance exists, because
    /// a template is built once and cannot be rebuilt when another style is
    /// selected; themes() reports the same values.
    static QStringList themeOptions();

private:
    /// Style sheet to install: the selected file if any, otherwise the built-in
    /// sheet of the current theme, with the override sheet appended when one was
    /// chosen.
    QString loadStyleSheet() const;
};

} // namespace we::style

#endif // WSKYSTYLE_H
