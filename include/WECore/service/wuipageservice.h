/**
 * @file wuipageservice.h
 * @brief Contract for discovering UI pages contributed by plugins.
 *
 * Pages are published as regular services: each provider registers itself with
 * WServiceRegistry under uipages::kIfaceId and describes the page through the
 * metadata keys below. Shells (for example the class software suite) discover
 * the contributed pages through WServiceRegistry and never need to include a
 * plugin-specific header.
 *
 * @author howdy213
 * @date 2026-10-31
 * @version 1.0.0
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
#ifndef WUIPAGESERVICE_H
#define WUIPAGESERVICE_H

namespace we::uipages {

/// Interface identifier every page contribution service declares.
inline constexpr auto kIfaceId = "we.ui.pages";

/// Service name prefix; the full name appends a unique provider id.
inline constexpr auto kServiceNamePrefix = "we.ui.page.";

/// Request topic prefix; page services are discovered, not invoked.
inline constexpr auto kTopicPrefix = "we.ui.page.topic.";

/// Broadcast topic asking contributors to create and register their pages.
inline constexpr auto kTopicCollect = "we.ui.pages.collect";

/// Metadata key: page title (QString).
inline constexpr auto kMetaTitle = "title";

/// Metadata key: friendly, ASCII-only URL key for this page (QString,
/// optional). Shells use it to build readable routes such as
/// `we-12345://suite?key=fastgh` instead of falling back to the provider UUID.
inline constexpr auto kMetaKey = "key";

/// Metadata key: page icon (QIcon, optional).
inline constexpr auto kMetaIcon = "icon";

/// Metadata key: short description (QString, optional).
inline constexpr auto kMetaDesc = "desc";

/// Metadata key: plugin README (QString, optional). Either an absolute path to
/// a local Markdown file, or an http(s) link such as a GitHub page. Shells
/// render the file or expose the link on the plugin introduction page.
inline constexpr auto kMetaReadme = "readme";

/// Metadata key: contribute this page to the shell's main-window sidebar
/// instead of its launcher grid (bool, optional, default false).
///
/// Shells that support a sidebar mount the page in the shell's own page stack
/// and switch to it when the contributed navigation item is activated, so the
/// page is not opened as a standalone tab. Plain shells may ignore the key.
inline constexpr auto kMetaSidebar = "sidebar";

/// Metadata key: monochrome SVG resource path used as the sidebar icon
/// (QString, optional). Falls back to a shell default when absent.
inline constexpr auto kMetaSidebarIcon = "sidebarIcon";

/// Metadata key: mount this sidebar page in the bar's footer group instead of
/// its main group (bool, optional, default false). Implies kMetaSidebar. Shells
/// that support a sidebar footer put such pages next to the fixed items (for
/// example "settings"), so the bar may show several footer entries.
inline constexpr auto kMetaSidebarFooter = "sidebarFooter";

} // namespace we::uipages

#endif // WUIPAGESERVICE_H
