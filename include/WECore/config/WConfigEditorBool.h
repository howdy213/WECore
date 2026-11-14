/**
 * @file WConfigEditorBool.h
 * @brief Editor widget for boolean items.
 *
 * @author howdy213
 * @date 2026-09-25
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
#ifndef WCONFIGEDITORBOOL_H
#define WCONFIGEDITORBOOL_H

#include "WConfigDataBool.h"
#include "WConfigEditorBase.h"
#include <QCheckBox>

namespace we::config {

// Editor for Bool items: a single checkbox bound to the item's temporary value.
class WE_EXPORT WConfigEditorBool : public WConfigEditorBase
{
public:
    WConfigEditorBool(WConfigItemWidget* parent = nullptr);
    void createEditor() override;
    void setConfigData(WConfigDataBase* data) override;
    WConfigDataBool* getData();
    WConfigDataBase* configData() override;
    void refreshFromData() override;

private:
    QCheckBox* m_boolCheck = nullptr;
};

} // namespace we::config

#endif // WCONFIGEDITORBOOL_H