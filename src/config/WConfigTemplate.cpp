/**
 * @file WConfigTemplate.cpp
 * @brief Implementation of WConfigTemplate.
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
#include "WECore/config/WConfigTemplate.h"
#include "WECore/config/WConfigDataCustom.h"
#include "WECore/config/WConfigDataDef.h"
#include <QDebug>
#include <QStringList>

namespace we::config {

/// Deep-copy a template item (recursively for objects) using its temporary value as the default.
static WConfigDataBase *createDataCopy(const WConfigDataBase *source,
                                       WConfigViewer *parent) {
    if (!source)
        return nullptr;

    DataType type = source->type();

    if (type == DataType::Custom) {
        auto *srcCustom = static_cast<const WConfigDataCustom *>(source);
        WConfigDataBase *copy = createCustomData(
            source->key(), srcCustom->typeName(), source->getTemporary(),
            source->info(), parent);
        if (copy) {
            copy->setIsFromTemplate(true);
            return copy;
        }
    }

    WConfigDataBase *copy = createDataByType(
        type, source->key(), source->getTemporary(), source->info(), parent);
    if (copy) {
        copy->setIsFromTemplate(true);
        return copy;
    }

    if (type == DataType::Object) {
        auto *srcObj = static_cast<const WConfigDataObject *>(source);
        auto *dstObj = new WConfigDataObject;
        dstObj->init(srcObj->key(), srcObj->info(), parent);
        for (WConfigDataBase *child : srcObj->content()->allConfigData()) {
            WConfigDataBase *childCopy = createDataCopy(child, dstObj->content());
            if (childCopy)
                dstObj->addChildData(childCopy, true);
        }
        dstObj->setEditMode(srcObj->editMode());
        dstObj->setDeletionPolicy(srcObj->deletionPolicy());
        dstObj->buildDefaultMap();
        dstObj->setIsFromTemplate(true);
        return dstObj;
    }

    return nullptr;
}

void WConfigTemplate::addInt(const QString &path, const QString &key,
                             int defaultValue, const Properties &properties,
                             WConfigViewer *parent) {
    WConfigItemInfo info;
    info.defaultValue(defaultValue);
    for (Property p : properties)
        info.property(p);
    addInt(path, key, info, parent);
}

void WConfigTemplate::addDouble(const QString &path, const QString &key,
                                double defaultValue, int decimals,
                                const Properties &properties,
                                WConfigViewer *parent) {
    WConfigItemInfo info;
    info.defaultValue(defaultValue).decimalPlaces(decimals);
    for (Property p : properties)
        info.property(p);
    addDouble(path, key, info, parent);
}

void WConfigTemplate::addString(const QString &path, const QString &key,
                                const QString &defaultValue,
                                const Properties &properties,
                                WConfigViewer *parent) {
    WConfigItemInfo info;
    info.defaultValue(defaultValue);
    for (Property p : properties)
        info.property(p);
    addString(path, key, info, parent);
}

void WConfigTemplate::addBool(const QString &path, const QString &key,
                              bool defaultValue, const Properties &properties,
                              WConfigViewer *parent) {
    WConfigItemInfo info;
    info.defaultValue(defaultValue);
    for (Property p : properties)
        info.property(p);
    addBool(path, key, info, parent);
}

void WConfigTemplate::addArray(const QString &path, const QString &key,
                               const QVariantList &defaultValue,
                               DataType elementType,
                               const Properties &properties,
                               WConfigViewer *parent) {
    WConfigItemInfo info;
    info.defaultValue(defaultValue).elementType(elementType);
    for (Property p : properties)
        info.property(p);
    addArray(path, key, info, parent);
}

void WConfigTemplate::addSelect(const QString &path, const QString &key,
                                const QString &defaultValue,
                                const QStringList &options,
                                const Properties &properties,
                                WConfigViewer *parent) {
    WConfigItemInfo info;
    info.defaultValue(defaultValue);
    info.options(options);
    for (Property p : properties)
        info.property(p);
    addSelect(path, key, info, parent);
}

void WConfigTemplate::addAction(const QString &path, const QString &key,
                                ActionCallback callback,
                                const Properties &properties,
                                WConfigViewer *parent) {
    WConfigItemInfo info;
    for (Property p : properties)
        info.property(p);
    info.callback(callback);
    addAction(path, key, info, parent);
}

WConfigDataObject *WConfigTemplate::addObject(const QString &path,
                                              const QString &key,
                                              const Properties &properties,
                                              WConfigViewer *parent) {
    WConfigItemInfo info;
    for (Property p : properties)
        info.property(p);
    return addObject(path, key, info, parent);
}

void WConfigTemplate::addObjectChild(WConfigDataObject *object,
                                     WConfigDataBase *childData) {
    if (!object || !childData)
        return;

    // Mark the whole subtree as template-provided
    std::function<void(WConfigDataBase *)> markSubtree =
        [&](WConfigDataBase *data) {
            data->setIsFromTemplate(true);
            if (data->type() == DataType::Object) {
                auto *obj = static_cast<WConfigDataObject *>(data);
                for (auto *child : obj->content()->allConfigData()) {
                    markSubtree(child);
                }
            }
        };
    markSubtree(childData);

    object->addChildData(childData);
}

void WConfigTemplate::addInt(const QString &path, const QString &key,
                             const WConfigItemInfo &info,
                             WConfigViewer *parent) {
    WConfigViewer *viewer = findViewer(path);
    // findViewer fails when a path segment collides with an existing data item;
    // bail out here to avoid dereferencing a null viewer below.
    if (!viewer)
        return;
    WConfigDataInt *data = new WConfigDataInt;
    data->init(key, info, parent ? parent : viewer);
    data->setIsFromTemplate(true);
    if (!viewer->addConfigData(data))
        delete data; // delete when not added (e.g. duplicate key at this level) to avoid a leak
}

void WConfigTemplate::addDouble(const QString &path, const QString &key,
                                const WConfigItemInfo &info,
                                WConfigViewer *parent) {
    WConfigViewer *viewer = findViewer(path);
    // findViewer fails when a path segment collides with an existing data item;
    // bail out here to avoid dereferencing a null viewer below.
    if (!viewer)
        return;
    WConfigDataDouble *data = new WConfigDataDouble;
    data->init(key, info, parent ? parent : viewer);
    data->setIsFromTemplate(true);
    if (!viewer->addConfigData(data))
        delete data; // delete when not added (e.g. duplicate key at this level) to avoid a leak
}

void WConfigTemplate::addString(const QString &path, const QString &key,
                                const WConfigItemInfo &info,
                                WConfigViewer *parent) {
    WConfigViewer *viewer = findViewer(path);
    // findViewer fails when a path segment collides with an existing data item;
    // bail out here to avoid dereferencing a null viewer below.
    if (!viewer)
        return;
    WConfigDataString *data = new WConfigDataString;
    data->init(key, info, parent ? parent : viewer);
    data->setIsFromTemplate(true);
    if (!viewer->addConfigData(data))
        delete data; // delete when not added (e.g. duplicate key at this level) to avoid a leak
}

void WConfigTemplate::addBool(const QString &path, const QString &key,
                              const WConfigItemInfo &info,
                              WConfigViewer *parent) {
    WConfigViewer *viewer = findViewer(path);
    // findViewer fails when a path segment collides with an existing data item;
    // bail out here to avoid dereferencing a null viewer below.
    if (!viewer)
        return;
    WConfigDataBool *data = new WConfigDataBool;
    data->init(key, info, parent ? parent : viewer);
    data->setIsFromTemplate(true);
    if (!viewer->addConfigData(data))
        delete data; // delete when not added (e.g. duplicate key at this level) to avoid a leak
}

void WConfigTemplate::addArray(const QString &path, const QString &key,
                               const WConfigItemInfo &info,
                               WConfigViewer *parent) {
    WConfigViewer *viewer = findViewer(path);
    // findViewer fails when a path segment collides with an existing data item;
    // bail out here to avoid dereferencing a null viewer below.
    if (!viewer)
        return;
    WConfigDataArray *data = new WConfigDataArray;
    data->init(key, info, parent ? parent : viewer);
    data->setIsFromTemplate(true);
    if (!viewer->addConfigData(data))
        delete data; // delete when not added (e.g. duplicate key at this level) to avoid a leak
}

void WConfigTemplate::addSelect(const QString &path, const QString &key,
                                const WConfigItemInfo &info,
                                WConfigViewer *parent) {
    WConfigViewer *viewer = findViewer(path);
    // findViewer fails when a path segment collides with an existing data item;
    // bail out here to avoid dereferencing a null viewer below.
    if (!viewer)
        return;
    WConfigDataSelect *data = new WConfigDataSelect;
    data->init(key, info, parent ? parent : viewer);
    data->setIsFromTemplate(true);
    if (!viewer->addConfigData(data))
        delete data; // delete when not added (e.g. duplicate key at this level) to avoid a leak
}

void WConfigTemplate::addAction(const QString &path, const QString &key,
                                const WConfigItemInfo &info,
                                WConfigViewer *parent) {
    WConfigViewer *viewer = findViewer(path);
    // findViewer fails when a path segment collides with an existing data item;
    // bail out here to avoid dereferencing a null viewer below.
    if (!viewer)
        return;
    WConfigDataAction *data = new WConfigDataAction;
    data->init(key, info, parent ? parent : viewer);
    data->setIsFromTemplate(true);
    if (!viewer->addConfigData(data))
        delete data; // delete when not added (e.g. duplicate key at this level) to avoid a leak
}

WConfigDataObject *WConfigTemplate::addObject(const QString &path,
                                              const QString &key,
                                              const WConfigItemInfo &info,
                                              WConfigViewer *parent) {
    WConfigViewer *viewer = findViewer(path);
    // findViewer fails when a path segment collides with an existing data item;
    // bail out here to avoid dereferencing a null viewer below.
    if (!viewer)
        return nullptr;
    WConfigDataObject *data = new WConfigDataObject;
    data->init(key, info, parent ? parent : viewer);
    data->setIsFromTemplate(true);
    if (!viewer->addConfigData(data)) {
        delete data;
        return nullptr;
    }
    return data;
}

void WConfigTemplate::addCustom(const QString &path, const QString &key,
                                const QString &typeName,
                                const QVariant &defaultValue,
                                const Properties &properties,
                                WConfigViewer *parent) {
    WConfigItemInfo info;
    info.displayName(key);
    info.defaultValue(defaultValue);
    info.defaultItem(typeName); // carry the custom type name through defaultItem()
    for (Property p : properties)
        info.property(p);
    addCustom(path, key, info, parent);
}

void WConfigTemplate::addCustom(const QString &path, const QString &key,
                                const WConfigItemInfo &info,
                                WConfigViewer *parent) {
    WConfigViewer *viewer = findViewer(path);
    // findViewer fails when a path segment collides with an existing data item;
    // bail out here to avoid dereferencing a null viewer below.
    if (!viewer)
        return;
    // The custom type name is carried by info.defaultItem()
    WConfigDataBase *data = createCustomData(key, info.defaultItem(),
                                             info.defaultValue(), info,
                                             parent ? parent : viewer);
    if (!data)
        return;
    data->setIsFromTemplate(true);
    if (!viewer->addConfigData(data))
        delete data; // delete when not added (e.g. duplicate key at this level) to avoid a leak
}

void WConfigTemplate::setDeletionPolicy(const QString &path,
                                        DeletionPolicy policy) {
    WConfigViewer *viewer = findViewer(path, true); // create the path if missing
    if (viewer)
        viewer->setDeletionPolicy(policy);
}

void WConfigTemplate::setDirectoryPolicy(const QString &path,
                                         AcceptPolicy policy,
                                         PolicyPropagation propagation,
                                         OverwriteMode overwrite,
                                         bool createIfNotExist) {
    WConfigViewer *viewer = findViewer(path, createIfNotExist);
    if (viewer)
        viewer->setDirectoryPolicy(policy, propagation, overwrite);
}

WConfigViewer *WConfigTemplate::findViewer(const QString &path,
                                           bool createIfNotExist) {
    WConfigViewer *viewer = this;
    QStringList parts = path.split("/", Qt::SkipEmptyParts);
    for (const QString &part : std::as_const(parts)) {
        WConfigViewer *child = viewer->findChildViewer(part);
        if (!child) {
            if (!createIfNotExist)
                return nullptr;
            child = new WConfigViewer(part, viewer);
            if (!viewer->addChild(child)) {
                delete child;
                child = nullptr;
                return nullptr;
            }
        }
        viewer = child;
    }
    return viewer;
}

void WConfigTemplate::clear() { clearAll(true); }

void WConfigTemplate::applyTo(WConfigViewer *target) const {
    applyViewerTo(this, target);
}

void WConfigTemplate::setViewerMeta(const QString &path,
                                    const QString &displayName,
                                    const QString &description) {
    WConfigViewer *viewer = findViewer(path, true);
    if (viewer) {
        viewer->setDisplayName(displayName);
        viewer->setDescription(description);
    }
}

void WConfigTemplate::applyViewerTo(const WConfigViewer *source,
                                    WConfigViewer *target) const {
    if (!source || !target)
        return;
    target->setDisplayName(source->displayName());
    target->setDescription(source->description());
    for (const WConfigDataBase *sourceData : source->allConfigData()) {
        WConfigDataBase *copy = createDataCopy(sourceData, target);
        if (copy && !target->addConfigData(copy))
            delete copy; // release the copy if it could not be added
    }
    for (const WConfigViewer *child : source->children()) {
        WConfigViewer *targetChild = new WConfigViewer(child->name(), target);
        if (!target->addChild(targetChild)) {
            delete targetChild; // skip this child directory on a name conflict
            continue;
        }
        applyViewerTo(child, targetChild);
    }
    applyPolicyTo(source, target);
}

void WConfigTemplate::applyPolicyTo(const WConfigViewer *source,
                                    WConfigViewer *target) const {
    target->setDirectoryPolicy(source->acceptPolicy(),
                               PolicyPropagation::ApplyToSelfOnly,
                               OverwriteMode::ForceOverwrite);
    for (const WConfigViewer *sourceChild : source->children()) {
        WConfigViewer *targetChild = target->findChildViewer(sourceChild->name());
        if (targetChild)
            applyPolicyTo(sourceChild, targetChild);
    }
}

} // namespace we::config