/**
 * @file WConfigViewer.cpp
 * @brief Implementation of WConfigViewer.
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
#include "WECore/config/WConfigViewer.h"
#include <QStringList>

namespace we::config {

WConfigViewer::WConfigViewer(const QString &name, WConfigViewer *parent)
    : m_name(name), m_parent(parent) {}
WConfigViewer::~WConfigViewer() {
    qDeleteAll(m_children);
    qDeleteAll(m_configData);
    qDeleteAll(m_groups);
}

WConfigGroupSpec *WConfigViewer::addGroup(const WConfigGroupSpec &spec) {
    if (spec.groupId.isEmpty())
        return nullptr;
    for (WConfigGroupSpec *g : std::as_const(m_groups)) {
        if (g->groupId == spec.groupId)
            return nullptr; // reject a duplicate id
    }
    auto *owned = new WConfigGroupSpec(spec);
    m_groups.append(owned);
    return owned;
}

bool WConfigViewer::removeGroup(const QString &groupId) {
    for (int i = 0; i < m_groups.size(); ++i) {
        if (m_groups[i]->groupId == groupId) {
            delete m_groups.takeAt(i);
            return true;
        }
    }
    return false;
}

WConfigGroupSpec *WConfigViewer::groupById(const QString &groupId) const {
    for (WConfigGroupSpec *g : std::as_const(m_groups)) {
        if (g->groupId == groupId)
            return g;
    }
    return nullptr;
}

void WConfigViewer::clearGroups() {
    qDeleteAll(m_groups);
    m_groups.clear();
}

void WConfigViewer::setGroups(const QList<WConfigGroupSpec *> &in) {
    // Replace existing groups: free the old ones, then take ownership of the new
    // pointers (the destructor frees them as well, so the caller must not keep them)
    qDeleteAll(m_groups);
    m_groups = in;
}

QString WConfigViewer::fullPath() const {
    if (m_parent && !m_parent->name().isEmpty())
        return m_parent->fullPath() + "/" + m_name;
    return m_name;
}

WConfigViewer *WConfigViewer::findChildViewer(const QString &path) {
    QStringList parts = path.split("/", Qt::SkipEmptyParts);
    if (parts.isEmpty())
        return nullptr;
    WConfigViewer *current = this;
    for (const QString &part : std::as_const(parts)) {
        if (current->indexStale())
            current->rebuildIndex();
        WConfigViewer *next = current->m_childIndex.value(part, nullptr);
        if (!next)
            return nullptr;
        current = next;
    }
    return current;
}

WConfigDataBase *WConfigViewer::findConfigData(const QString &path) {
    QStringList parts = path.split("/", Qt::SkipEmptyParts);
    if (parts.isEmpty())
        return nullptr;
    // All segments but the last must be directories; the last is a data-item key
    WConfigViewer *current = this;
    for (int i = 0; i < parts.size(); ++i) {
        const QString &key = parts[i];
        if (current->indexStale())
            current->rebuildIndex();
        if (i == parts.size() - 1)
            return current->m_itemIndex.value(key, nullptr);
        current = current->m_childIndex.value(key, nullptr);
        if (!current)
            return nullptr;
    }
    return nullptr;
}

void WConfigViewer::rebuildIndex() const {
    m_childIndex.clear();
    for (WConfigViewer *child : m_children)
        m_childIndex.insert(child->name(), child);
    m_itemIndex.clear();
    for (WConfigDataBase *data : m_configData)
        m_itemIndex.insert(data->key(), data);
    m_indexDirty = false;
}

bool WConfigViewer::indexStale() const {
    // A size mismatch means the lists were mutated outside the accessors (raw
    // access through mutableChildren()/mutableConfigData()), so the cache has to
    // be rebuilt; a rename or reparent raises m_indexDirty explicitly.
    return m_indexDirty || m_childIndex.size() != m_children.size() ||
           m_itemIndex.size() != m_configData.size();
}

bool WConfigViewer::addChild(WConfigViewer *child, bool force) {
    if (!child)
        return false;
    if(!force)if(child->isEffectivelyLocked())return false;
    for (WConfigViewer *c : m_children) {
        if (c->name() == child->name()) {
            qWarning() << "addChild: child with name" << child->name()
                       << "already exists";
            return false;
        }
    }
    if (getConfigData(child->name())) {
        qWarning() << "addChild: a data item with name" << child->name()
                   << "already exists";
        return false;
    }
    m_children.append(child);
    m_indexDirty = true; // a same-sized add+remove would otherwise keep a stale index
    return true;
}

bool WConfigViewer::removeChild(WConfigViewer* child, bool force) {
    if (!child || !m_children.contains(child))
        return false;
    if (!force && isEffectivelyLocked()) {
        qWarning() << "removeChild: viewer is locked";
        return false;
    }
    m_children.removeOne(child);
    delete child;
    m_indexDirty = true;
    return true;
}

bool WConfigViewer::addConfigData(WConfigDataBase *data, bool force) {
    if (!data)
        return false;
    if(!force)if(data->isEffectivelyLocked())return false;
    if (getConfigData(data->key())) {
        qWarning() << "addConfigData: data item with key" << data->key()
                   << "already exists";
        return false;
    }
    for (WConfigViewer *child : m_children) {
        if (child->name() == data->key()) {
            qWarning() << "addConfigData: a child viewer with name" << data->key()
                       << "already exists";
            return false;
        }
    }
    data->setParent(this);
    m_configData.append(data);
    m_indexDirty = true;
    return true;
}
bool WConfigViewer::removeConfigData(WConfigDataBase *data, bool force) {
    if (!data)
        return false;
    if(!force)if(data->isEffectivelyLocked())return false;
    const bool removed = m_configData.removeOne(data);
    if (removed)
        m_indexDirty = true;
    return removed;
}

bool WConfigViewer::clearAll(bool force) {
    if(!force)if(this->isEffectivelyLocked())return false;
    qDeleteAll(m_children);
    m_children.clear();
    qDeleteAll(m_configData);
    m_configData.clear();
    m_indexDirty = true;
    return true;
}

void WConfigViewer::setDisplayFilter(WConfigFilterMode mode, const QStringList &keys) {
    m_filterMode = mode;
    m_filterKeys = keys;
}

bool WConfigViewer::isDisplayAllowed(const QString &key) const {
    for (const WConfigViewer *node = this; node; node = node->m_parent) {
        switch (node->m_filterMode) {
        case WConfigFilterMode::None:
            break;
        case WConfigFilterMode::Whitelist:
            // An empty key list means "no restriction" (a freshly switched filter).
            if (!node->m_filterKeys.isEmpty() && !node->m_filterKeys.contains(key))
                return false;
            break;
        case WConfigFilterMode::Blacklist:
            // A blacklist entry hides the key no matter what a descendant allows.
            if (node->m_filterKeys.contains(key))
                return false;
            break;
        }
    }
    return true;
}

WConfigDataBase *WConfigViewer::getConfigData(const QString &key) const {
    if (indexStale())
        rebuildIndex();
    return m_itemIndex.value(key, nullptr);
}

WConfigViewer *WConfigViewer::findOrCreateChild(const QString &name) {
    for (WConfigViewer *child : std::as_const(m_children))
        if (child->name() == name)
            return child;
    WConfigViewer *newChild = new WConfigViewer(name, this);
    if (!addChild(newChild)) {
        delete newChild;
        newChild = nullptr;
    }
    return newChild;
}

void WConfigViewer::setDirectoryPolicy(AcceptPolicy policy,
                                       PolicyPropagation propagation,
                                       OverwriteMode overwrite,
                                       bool createIfNotExist) {
    Q_UNUSED(createIfNotExist);
    if (propagation == PolicyPropagation::ApplyToSelfOnly) {
        m_acceptPolicy = policy;
        return;
    }
    std::function<void(WConfigViewer *)> apply = [&](WConfigViewer *node) {
        if (overwrite == OverwriteMode::ForceOverwrite ||
            node->m_acceptPolicy == AcceptPolicy::DEFAULT) {
            node->m_acceptPolicy = policy;
        }
        for (WConfigViewer *child : std::as_const(node->m_children))
            apply(child);
    };
    apply(this);
}
AcceptPolicy WConfigViewer::effectiveAcceptPolicy() const {
    if (m_acceptPolicy != AcceptPolicy::DEFAULT)
        return m_acceptPolicy;
    if (m_parent)
        return m_parent->effectiveAcceptPolicy();
    return AcceptPolicy::REFUSE; // the root refuses by default
}
bool WConfigViewer::isEffectivelyLocked() const {
    if (isLocked())
        return true;
    if (m_parent)
        return m_parent->isEffectivelyLocked();
    return false;
}
} // namespace we::config