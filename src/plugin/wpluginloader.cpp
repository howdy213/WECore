/**
 * @file wpluginloader.cpp
 * @brief Implementation of WPluginLoader.
 *
 * @author howdy213
 * @date 2026-10-10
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
#include "WECore/plugin/wpluginloader.h"

#include "WECore/plugin/wplugin.h"
#include "WECore/plugin/wpluginmanager.h"

using namespace we::Consts;

namespace we {

WPluginLoader::WPluginLoader(WPluginManager *manager, QObject *parent)
    : QObject(parent), m_manager(manager) {}

WPluginLoader::~WPluginLoader() = default;

void WPluginLoader::setInitDecorator(const QUuid &pluginId, InitProc proc) {
    if (pluginId.isNull())
        return;
    m_decorators.insert(pluginId, std::move(proc));
}

void WPluginLoader::clearInitDecorator(const QUuid &pluginId) {
    m_decorators.remove(pluginId);
}

void WPluginLoader::setGlobalInitDecorator(InitProc proc) {
    m_globalDecorator = std::move(proc);
}

WPluginLoader::InitProc WPluginLoader::globalInitDecorator() const {
    return m_globalDecorator;
}

void WPluginLoader::setMainChooser(MainChooser chooser) {
    m_chooser = std::move(chooser);
}

WPluginLoader::MainChooser WPluginLoader::mainChooser() const {
    return m_chooser;
}

WPluginLoader::InitProc WPluginLoader::decoratorFor(const QUuid &id) const {
    return m_decorators.value(id);
}

bool WPluginLoader::loadAndInit(const QUuid &id, const InitProc &extra) {
    if (!m_manager)
        return false;

    WPlugin *plugin = m_manager->getPluginById(id);
    if (!plugin || !m_manager->isPluginEnabled(plugin))
        return false;

    if (!m_manager->loadPlugin(plugin))
        return false;

    // Chain the decorators in order: host-provided, global, then per-plugin.
    QList<InitProc> procs;
    if (extra)
        procs.append(extra);
    if (m_globalDecorator)
        procs.append(m_globalDecorator);
    const InitProc decorator = decoratorFor(id);
    if (decorator)
        procs.append(decorator);

    InitProc combined = [procs](WMessage &msg) {
        for (const InitProc &proc : procs)
            proc(msg);
    };
    return m_manager->initPlugin(plugin, combined);
}

void WPluginLoader::loadAll() {
    if (!m_manager)
        return;
    const QVector<QUuid> order = m_manager->topologicalOrder();
    for (const QUuid &id : order)
        loadAndInit(id);
}

QUuid WPluginLoader::loadMainAndRest(const QUuid &preferred, InitProc mainProc) {
    if (!m_manager)
        return QUuid();

    QUuid mainId = m_manager->electMainWidget(preferred);

    // Several main-widget candidates: let the host break the tie.
    if (mainId.isNull() && m_chooser) {
        QVector<QUuid> candidates;
        const QVector<WPlugin *> plugins = m_manager->allPluginsInst();
        for (WPlugin *plugin : plugins) {
            if (plugin->mainWidget() && m_manager->isPluginEnabled(plugin))
                candidates.append(plugin->localUuid());
        }
        if (candidates.size() > 1) {
            const QUuid chosen = m_chooser(candidates);
            if (chosen.isNull())
                return QUuid();
            mainId = m_manager->electMainWidget(chosen);
        }
    }

    // The main widget goes first: it may register decorators for the others.
    if (!mainId.isNull())
        loadAndInit(mainId, mainProc ? mainProc : InitProc());

    const QVector<QUuid> order = m_manager->topologicalOrder();
    for (const QUuid &id : order) {
        if (id == mainId)
            continue;
        loadAndInit(id);
    }
    return mainId;
}

} // namespace we
