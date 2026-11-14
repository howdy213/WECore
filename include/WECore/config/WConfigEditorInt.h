/**
 * @file WConfigEditorInt.h
 * @brief Editor widget for integer items.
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
#ifndef WCONFIGEDITORInt_H
#define WCONFIGEDITORInt_H

#include "WConfigDataInt.h"
#include "WConfigEditorBase.h"
#include <QSpinBox>

namespace we::config {

// Editor for Int items: a spin box spanning the full int range.
class WE_EXPORT WConfigEditorInt : public WConfigEditorBase
{
public:
    WConfigEditorInt(WConfigItemWidget* parent = nullptr);
    void createEditor() override;
    void setConfigData(WConfigDataBase* data) override;
    WConfigDataInt* getData();
    WConfigDataBase* configData() override;
    void refreshFromData() override;

private:
    QSpinBox* m_intSpin = nullptr;
};

} // namespace we::config

#endif // WCONFIGEDITORInt_H