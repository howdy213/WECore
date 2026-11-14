/**
 * @file weclass.cpp
 * @brief Implementation file for the WE class manager.
 * @author howdy213
 * @date 2026-09-25
 * @version 2.1.0
 *
 * @copyright Copyright 2025-2026 howdy213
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
#include "WECore/utils/wpath.h"
#include "WECore/config/WConfig.h"
#include "WECore/plugin/wpluginloader.h"
#include "WECore/plugin/wpluginmanager.h"
#include "WECore/system/winstanceguard.h"
#include "WECore/system/wlocalserver.h"
#include "WECore/system/wurlscheme.h"
#include "WECore/we/webase.h"
#include "WECore/widget/wwidgetmanager.h"
#include "WECore/service/wserviceregistry.h"

#include "WECore/we/weclass.h"

using namespace we::Consts;
namespace we {

/**
 * @class WEClassPrivate
 * @brief Private implementation class for WEClass.
 */
class WEClassPrivate {
public:
    WEBase *base = nullptr;
};

WEClass::WEClass(WEBase *base) {
    d = new WEClassPrivate;
    d->base = base;
}

WEClass::~WEClass() {
    delete d;
    d = nullptr;
}

// Each accessor fetches a manager the WEBase stored under a well-known key,
// cast back to its concrete type (see we::Consts::Public).

we::config::WConfig *WEClass::configManager() {
    return d->base->getWEBaseData()->getData<we::config::WConfig *>(Public::Config);
}

WPath *WEClass::pathManager() {
    return d->base->getWEBaseData()->getData<WPath *>(Public::Path);
}

WPluginManager *WEClass::pluginManager() {
    return d->base->getWEBaseData()->getData<WPluginManager *>(Public::PManager);
}

WPluginLoader *WEClass::pluginLoader() {
    return d->base->getWEBaseData()->getData<WPluginLoader *>(Public::PluginLoader);
}

WInstanceGuard *WEClass::instanceGuard() {
    return d->base->getWEBaseData()->getData<WInstanceGuard *>(
        Public::InstanceGuard);
}

WUrlScheme *WEClass::urlScheme() {
    return d->base->getWEBaseData()->getData<WUrlScheme *>(Public::UrlScheme);
}

WLocalServer *WEClass::localServer() {
    return d->base->getWEBaseData()->getData<WLocalServer *>(Public::LocalServer);
}

WWidgetManager *WEClass::widgetManager() {
    return d->base->getWEBaseData()->getData<WWidgetManager *>(Public::WManager);
}

WServiceRegistry *WEClass::serviceRegistry() {
    return d->base->getWEBaseData()->getData<WServiceRegistry *>(
        Public::ServiceRegistry);
}

} // namespace we