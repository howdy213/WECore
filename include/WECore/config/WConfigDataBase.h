/**
 * @file WConfigDataBase.h
 * @brief Base class of all configuration data items.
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
#ifndef WCONFIGDATABASE_H
#define WCONFIGDATABASE_H

#include "WConfigDef.h"
#include "WConfigItemInfo.h"
#include <QString>
#include <QVariant>
#include <functional>

namespace we::config {

class WConfigViewer;

class WE_EXPORT WConfigDataBase {
public:
    WConfigDataBase(const WConfigDataBase &) = delete;
    WConfigDataBase &operator=(const WConfigDataBase &) = delete;
    WConfigDataBase(WConfigDataBase &&) = delete;
    WConfigDataBase &operator=(WConfigDataBase &&) = delete;
    virtual ~WConfigDataBase() { notifyDestroy(); }

    virtual WConfigDataBase *init(const QString &key, const WConfigItemInfo &info,
                                  WConfigViewer *parent = nullptr) = 0;

    QString fullPath() const;
    DataType type() const { return m_type; }
    QString key() const { return m_key; }
    WConfigViewer *parent() const { return m_parent; }
    const WConfigItemInfo &info() const { return m_info; }
    void setInfo(const WConfigItemInfo &info) { m_info = info; }
    // Runtime rewrite of the item info (title / description / default value /
    // properties) followed by a change notification, so observers such as the
    // settings UI pick the new metadata up immediately. setInfo() stays silent.
    void setInfoRuntime(const WConfigItemInfo &info);
    void setParent(WConfigViewer *parent) { m_parent = parent; }
    bool isFromTemplate() const { return m_isFromTemplate; }
    void setIsFromTemplate(bool from) { m_isFromTemplate = from; }

    virtual QVariant getTemporary() const = 0;
    // Returns true if the set value differs from the previous value
    // None of the functions below check isEffectivelyLocked internally, so that WConfigWidget saves do not fail
    virtual bool setTemporary(const QVariant &value) = 0;
    virtual QVariant getPersistent() const = 0;
    virtual bool setPersistent(const QVariant &val, bool emitSignal = true) = 0;
    virtual bool revertToPersistent();
    virtual bool revertToDefault();
    virtual bool syncPersistent(bool emitSignal = true);
    virtual bool modified() const;

    virtual void forEachChild(std::function<void(WConfigDataBase *)>) const {}
    virtual void syncPersistentRecursive(bool emitSignal = true) {
        syncPersistent(emitSignal);
    }
    virtual void revertToPersistentRecursive() { revertToPersistent(); }

    virtual QVariant toVariant() const = 0;
    virtual bool fromVariant(const QVariant &variant) = 0;

    bool hasProperty(Property prop) const;
    // Dynamically set/clear a property at runtime (writes to info and notifies observers / configChanged)
    void setPropertyRuntime(Property prop, bool on);

public:
    using ChangeCallback = std::function<void(WConfigDataBase *)>;
    void addObserver(WConfigItemRef *observer);
    void removeObserver(WConfigItemRef *observer);
    void lock() { ++m_lockCount; }
    void unlock() {
        if (m_lockCount > 0)
            --m_lockCount;
    }
    bool isLocked() const { return m_lockCount > 0; }
    bool isEffectivelyLocked() const;
    // Explicitly notify observers that this data item changed. setTemporary does not
    // notify by itself (to avoid editor write loops), so external writes through
    // references (WConfigItemRef / WConfigDirRef) must call this method to let
    // observers such as settings pages refresh their display.
    void notifyChange();

protected:
    WConfigDataBase() = default;
    void init(DataType type, const QString &key, const WConfigItemInfo &info,
              WConfigViewer *parent = nullptr);
    void notifyDestroy();
    bool m_isFromTemplate = false;
    DataType m_type = DataType::None;
    QString m_key;
    WConfigItemInfo m_info;
    WConfigViewer *m_parent = nullptr;

    QList<WConfigItemRef *> m_observers;
    int m_lockCount = 0;
};

} // namespace we::config

#endif // WCONFIGDATABASE_H