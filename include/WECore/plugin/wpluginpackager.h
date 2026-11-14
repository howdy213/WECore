/**
 * @file wpluginpackager.h
 * @brief Packages plugin folders into a .zip archive and installs one back.
 *
 * Export takes one or more plugin folders and writes them into a single archive
 * whose root holds those folders, so the archive can be extracted over a plugins
 * directory without further arrangement. Import is the other direction: it
 * extracts such an archive into the plugins directory and registers every plugin
 * folder it contains in the plugin list file, so the next scan (or the hot-plug
 * watcher) finds them.
 *
 * Following the way a design system publishes distributable units, an archive
 * written by exportBundle() also carries a manifest ("we-bundle.json"): every
 * package and plugin it holds is described by name, uuid, version and
 * dependencies. A dependency closure can be exported with the selected folders,
 * and import can inspect the manifest and report conflicts and missing
 * dependencies before a single byte is written to disk.
 *
 * Only the file layout is handled here; whether a plugin is loadable stays the
 * business of the scanner and the manager. The implementation uses Qt's private
 * zip reader/writer (QT += core-private), so no third party archiver is needed.
 *
 * @author howdy213
 * @date 2026-10-11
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
#ifndef WPLUGINPACKAGER_H
#define WPLUGINPACKAGER_H

#include <QList>
#include <QString>
#include <QStringList>

#include "WECore/def/wedef.h"

namespace we {

/**
 * @brief Creates and installs plugin archives.
 *
 * Stateless; every entry point reports what happened through Result.
 */
class WE_EXPORT WPluginPackager {
public:
    /// One package or plugin described by the bundle manifest.
    struct Entry {
        QString key;                ///< Top-level folder key.
        QString kind;               ///< Bundle::KindPackage or KindPlugin.
        QString folder;             ///< Top-level folder of the descriptor.
        QString descriptor;         ///< Descriptor path inside the bundle.
        QString name;               ///< Display name (PackageName or Name).
        QString uuid;               ///< Declared Uuid ("" when absent).
        QString version;            ///< Declared Version ("" when absent).
        QStringList dependencies;   ///< Required dependency references.
        QStringList optionalDependencies; ///< Optional dependency references.
    };

    /// Options of a bundle installation.
    struct ImportOptions {
        bool overwrite = false;    ///< Replace folders that already exist.
        bool removeManifest = true; ///< Delete the manifest after extraction.
    };

    /// Outcome of a packaging or installation step.
    struct Result {
        bool ok = false;       ///< Whether the step succeeded.
        QString error;         ///< Reason when @c ok is false.
        QStringList entries;   ///< Top-level entries written or extracted.
        QStringList plugins;   ///< Plugin keys found in the archive or archived.
        QString descriptor;    ///< Plugin descriptor of a single-plugin operation.
        QStringList conflicts; ///< Top-level folders already present on import.
        QStringList missingDependencies; ///< Dependencies neither installed nor bundled.
        QStringList warnings;  ///< Non fatal remarks of the last operation.
        QList<Entry> manifest; ///< Entries described by the bundle manifest.
        QString manifestJson;  ///< Raw manifest text of the inspected archive.
    };

    /**
     * @brief Writes the plugin folder @p pluginDir into @p zipFile.
     *
     * The folder itself becomes the root entry of the archive, keeping its name,
     * so importing the archive recreates the same directory.
     */
    static Result exportPlugin(const QString &pluginDir, const QString &zipFile);

    /// Writes every folder of @p pluginDirs into the single archive @p zipFile.
    static Result exportPlugins(const QStringList &pluginDirs,
                                const QString &zipFile);

    /**
     * @brief Writes @p folders of @p pluginsDir into a bundle with a manifest.
     *
     * @param pluginsDir Directory holding the plugin list and every folder.
     * @param folders    Top-level folder names to export (package or plugin).
     * @param zipFile    Archive to write.
     * @param includeDependencies When true, required dependencies outside the
     *        selected folders are pulled in automatically (dependency closure).
     *
     * Runtime data under a package storage root (temp, logs, data, config) is
     * never archived; static resources stay in the bundle.
     */
    static Result exportBundle(const QString &pluginsDir,
                               const QStringList &folders,
                               const QString &zipFile,
                               bool includeDependencies = true);

    /// Extracts @p zipFile into @p targetDir; does not touch the plugin list.
    static Result extractArchive(const QString &zipFile,
                                 const QString &targetDir);

    /**
     * @brief Reads the manifest and the top-level entries without extracting.
     *
     * Use the result to show a preflight summary (packages, versions,
     * dependencies) before calling importPlugin().
     *
     * When @p pluginsDir is given, the preflight is completed against the
     * installation: existing top-level folders are reported in conflicts,
     * required dependencies that are neither installed nor bundled in
     * missingDependencies, and descriptors whose bundled version differs from
     * the installed one are reported in warnings.
     */
    static Result inspectArchive(const QString &zipFile,
                                 const QString &pluginsDir = QString());

    /**
     * @brief Extracts @p zipFile into @p pluginsDir and registers its plugins.
     *
     * Every extracted top-level folder holding a plugin or package descriptor
     * is added to @p pluginsDir/plugins.json when it is not listed there yet,
     * which is the file the scanner reads; an already listed plugin keeps its
     * current entry. Existing folders are only replaced when the import options
     * allow it; otherwise nothing is extracted and the conflicts are reported.
     */
    static Result importPlugin(const QString &zipFile, const QString &pluginsDir);

    /// Same as importPlugin() with explicit options.
    static Result importPlugin(const QString &zipFile, const QString &pluginsDir,
                               const ImportOptions &options);

    /// Archive name suggested for @p pluginDir: the folder name plus ".zip".
    static QString suggestedArchiveName(const QString &pluginDir);

    /// Full path of the archive exportPlugin() writes for @p pluginDir.
    static QString suggestedArchivePath(const QString &pluginDir);

    /// File name of the plugin list inside a plugins directory.
    static QString pluginListFileName();
};

} // namespace we

#endif // WPLUGINPACKAGER_H
