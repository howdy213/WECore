/**
 * @file wpluginloader.h
 * @brief Orchestrates the shared plugin load pipeline.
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
#ifndef WPLUGINLOADER_H
#define WPLUGINLOADER_H

#include <QHash>
#include <QObject>
#include <QUuid>
#include <QVector>
#include <functional>

#include "WECore/def/wedef.h"
#include "WECore/plugin/wpluginmessage.h"

namespace we {

class WPluginManager;

/**
 * @brief Drives the plugin load pipeline that every host shares.
 *
 * Centralises the "elect the single main widget, load it, then load the rest
 * in dependency order" sequence that used to be re-implemented by each host and
 * by each plugin claiming to be a main widget.
 *
 * A host or main plugin may register an init decorator per plugin, so context
 * (for example an application kernel) is injected into every plugin's init
 * message without the main plugin having to load the other plugins itself.
 * This is a generic mechanism and does not reference any concrete plugin.
 */
class WE_EXPORT WPluginLoader : public QObject {
    Q_OBJECT
    Q_DISABLE_COPY(WPluginLoader)

public:
    /// Callback that may extend a plugin's init message.
    using InitProc = std::function<void(WMessage &msg)>;

    /**
     * @brief Resolves the main widget when several candidates exist.
     * @param candidates Local UUIDs of every usable main-widget candidate.
     * @return The chosen candidate's local UUID, or a null UUID to abort.
     */
    using MainChooser = std::function<QUuid(const QVector<QUuid> &candidates)>;

    /**
     * @param manager Owning plugin manager (must outlive the loader).
     * @param parent  Optional QObject parent.
     */
    explicit WPluginLoader(WPluginManager *manager, QObject *parent = nullptr);

    ~WPluginLoader() override;

    /// Loads and initialises every enabled, resolvable plugin in dependency
    /// order. Disabled plugins are skipped.
    void loadAll();

    /**
     * @brief Elects the single main widget, initialises it, then initialises
     *        the remaining enabled plugins in dependency order.
     * @param preferred Preferred main widget (e.g. a persisted user choice).
     * @param mainProc  Optional callback extending the MAIN plugin's init msg.
     * @return The elected main widget's local UUID, or a null UUID when no
     *         usable main widget exists (the remaining plugins are still
     *         loaded).
     */
    QUuid loadMainAndRest(const QUuid &preferred = QUuid(),
                          InitProc mainProc = {});

    /// Registers a per-plugin init decorator, applied whenever the loader
    /// initialises that plugin.
    void setInitDecorator(const QUuid &pluginId, InitProc proc);

    /// Removes the decorator registered for @p pluginId.
    void clearInitDecorator(const QUuid &pluginId);

    /// Registers a decorator applied to every plugin the loader initialises.
    /// Lets a main widget inject shared context (e.g. an application kernel)
    /// into all plugins with a single call.
    void setGlobalInitDecorator(InitProc proc);

    /// Current global decorator (may be empty).
    InitProc globalInitDecorator() const;

    /// Sets the callback used to break a main-widget tie.
    void setMainChooser(MainChooser chooser);

    /// Current main-widget tie-breaker (may be empty).
    MainChooser mainChooser() const;

    /**
     * @brief Loads and initialises one registered plugin through the pipeline.
     * @param id    Local UUID of the plugin.
     * @param extra Optional callback chained in before the global and
     *              per-plugin decorators.
     * @return true when the plugin was loaded and initialised.
     *
     * Used by the hot-plug watcher so plugins copied in at runtime receive the
     * same init context as the ones loaded at start-up.
     */
    bool loadAndInit(const QUuid &id, const InitProc &extra = {});

private:
    InitProc decoratorFor(const QUuid &id) const;

    WPluginManager *m_manager = nullptr;
    QHash<QUuid, InitProc> m_decorators;
    InitProc m_globalDecorator;
    MainChooser m_chooser;
};

} // namespace we

Q_DECLARE_METATYPE(we::WPluginLoader *)

#endif // WPLUGINLOADER_H
