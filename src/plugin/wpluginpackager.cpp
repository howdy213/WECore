/**
 * @file wpluginpackager.cpp
 * @brief Implementation of the plugin archive packager.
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
#include "WECore/plugin/wpluginpackager.h"

#include "WECore/def/wedef.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

#include <QtCore/private/qzipreader_p.h>
#include <QtCore/private/qzipwriter_p.h>

#include <algorithm>
#include <utility>

namespace we {

using namespace Consts;

namespace {

/// The class is not a QObject, so it translates explicitly.
QString packagerTr(const char *text) {
    return QCoreApplication::translate("WPluginPackager", text);
}

QJsonObject readJsonObject(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return QJsonObject();
    return QJsonDocument::fromJson(file.readAll()).object();
}

/// Normalizes an archive path to '/' separators.
QString normalizedEntryPath(const QString &path) {
    QString normalized = path;
    normalized.replace('\\', '/');
    return normalized;
}

/// Whether an archive entry stays inside the extraction directory.
bool isSafeRelativePath(const QString &path) {
    if (path.isEmpty() || QDir::isAbsolutePath(path) || path.startsWith('/'))
        return false;
    const QStringList parts = path.split('/', Qt::SkipEmptyParts);
    if (parts.isEmpty())
        return false;
    for (const QString &part : parts) {
        if (part == "..")
            return false;
        // A leading drive letter would escape the target on Windows.
        if (part.size() > 1 && part.at(1) == ':')
            return false;
    }
    return true;
}

/// String list of a manifest or descriptor array.
QStringList jsonStringList(const QJsonValue &value) {
    QStringList list;
    const QJsonArray array = value.toArray();
    for (const QJsonValue &entry : array) {
        const QString text = entry.toString();
        if (!text.isEmpty())
            list << text;
    }
    return list;
}

/// Whether @p object describes a plugin (File) or a package (Plugins).
bool isDescriptorObject(const QJsonObject &object) {
    return object.contains(QString::fromLatin1(Plugin::RelativePath)) ||
           object.value(QString::fromLatin1(Plugins::Plugins)).isObject();
}

/// Top-level folder of @p dirAbs below @p pluginsDir ("" when it is the root).
QString topFolderOf(const QString &pluginsDir, const QString &dirAbs) {
    const QString relative =
        normalizedEntryPath(QDir(pluginsDir).relativeFilePath(dirAbs));
    return relative.section('/', 0, 0);
}

/// Whether @p path equals or lies below any of @p roots.
bool pathIsInside(const QString &path, const QStringList &roots) {
    const QString cleaned = QDir::cleanPath(path);
    for (const QString &root : roots) {
        if (root.isEmpty())
            continue;
        if (cleaned.compare(root, Qt::CaseInsensitive) == 0)
            return true;
        if (cleaned.startsWith(root + QLatin1Char('/'), Qt::CaseInsensitive))
            return true;
    }
    return false;
}

/// One descriptor found while scanning a plugins directory.
struct Descriptor {
    QString absPath;      ///< Absolute descriptor path.
    QString dirAbs;       ///< Directory holding the descriptor.
    QString folder;       ///< Top-level folder below the plugins directory.
    QJsonObject object;   ///< Parsed descriptor content.
    bool isContainer = false; ///< True for a package (lists child plugins).
    QString name;         ///< PackageName / Name.
    QString uuid;         ///< Declared Uuid ("" when absent).
    QString version;      ///< Declared Version ("" when absent).
    QStringList dependencies; ///< Required dependencies.
    QStringList optionalDependencies; ///< Optional dependencies.
    QStringList storageRoots; ///< Absolute storage roots declared by DataPath.
};

/// Parses @p info below @p dirAbs into a descriptor record.
Descriptor descriptorFrom(const QJsonObject &object, const QString &absPath,
                          const QString &dirAbs, const QString &pluginsDir) {
    Descriptor desc;
    desc.absPath = absPath;
    desc.dirAbs = dirAbs;
    desc.folder = topFolderOf(pluginsDir, dirAbs);
    desc.object = object;
    desc.isContainer = object.value(QString::fromLatin1(Plugins::Plugins)).isObject();
    desc.uuid = object.value(QString::fromLatin1(Package::Uuid)).toString();
    desc.name = desc.isContainer
                    ? object.value(QString::fromLatin1(Package::Name)).toString()
                    : object.value(QString::fromLatin1(Plugin::Name)).toString();
    desc.version = object.value(QString::fromLatin1(Package::Version)).toString();
    desc.dependencies =
        jsonStringList(object.value(QString::fromLatin1(Plugin::Dependencies))) +
        jsonStringList(object.value(QString::fromLatin1(Plugin::Depends)));
    desc.optionalDependencies = jsonStringList(
        object.value(QString::fromLatin1(Plugin::OptionalDependencies)));
    const QString dataPath =
        object.value(QString::fromLatin1(Package::DataPath)).toString();
    if (!dataPath.isEmpty()) {
        const QString root =
            QDir::cleanPath(QDir(dirAbs).absoluteFilePath(dataPath));
        desc.storageRoots << root;
    }
    return desc;
}

/// Scans @p dirAbs recursively for desccriptors, skipping runtime storage.
void scanDescriptors(const QString &dirAbs, const QString &pluginsDir,
                     QList<Descriptor> &out, QStringList &storageRoots) {
    const QString listName = WPluginPackager::pluginListFileName();
    const QString manifestName(QString::fromLatin1(Bundle::ManifestName));

    const QFileInfoList jsonFiles = QDir(dirAbs).entryInfoList(
        QStringList() << "*.json", QDir::Files | QDir::NoSymLinks, QDir::Name);
    for (const QFileInfo &info : jsonFiles) {
        if (info.fileName().compare(listName, Qt::CaseInsensitive) == 0 ||
            info.fileName().compare(manifestName, Qt::CaseInsensitive) == 0)
            continue;
        const QJsonObject object = readJsonObject(info.absoluteFilePath());
        if (!isDescriptorObject(object))
            continue;
        const Descriptor desc =
            descriptorFrom(object, info.absoluteFilePath(), dirAbs, pluginsDir);
        storageRoots << desc.storageRoots;
        out << desc;
    }

    const QFileInfoList subDirs = QDir(dirAbs).entryInfoList(
        QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks, QDir::Name);
    for (const QFileInfo &sub : subDirs) {
        // Runtime data lives below a package storage root: never read it as
        // descriptors when a folder declares a DataPath.
        if (pathIsInside(sub.absoluteFilePath(), storageRoots)) {
            const QString name = sub.fileName().toLower();
            if (name == QLatin1String(Package::DirTemp) ||
                name == QLatin1String(Package::DirLogs) ||
                name == QLatin1String(Package::DirData) ||
                name == QLatin1String(Package::DirConfig))
                continue;
        }
        scanDescriptors(sub.absoluteFilePath(), pluginsDir, out, storageRoots);
    }
}

/// Adds @p dir recursively below @p prefix, leaving runtime data out.
bool addDirectoryToArchive(QZipWriter &writer, const QDir &dir,
                           const QString &prefix, const QStringList &storageRoots,
                           bool insideStorage, QString *error) {
    const QFileInfoList entries = dir.entryInfoList(
        QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden |
            QDir::NoSymLinks);
    for (const QFileInfo &info : entries) {
        const QString entryName = prefix + info.fileName();
        if (info.isDir()) {
            const QString absDir = info.absoluteFilePath();
            const bool inStorage = insideStorage || pathIsInside(absDir, storageRoots);
            if (inStorage) {
                const QString lowered = info.fileName().toLower();
                if (lowered == QLatin1String(Package::DirTemp) ||
                    lowered == QLatin1String(Package::DirLogs) ||
                    lowered == QLatin1String(Package::DirData) ||
                    lowered == QLatin1String(Package::DirConfig))
                    continue;
            }
            writer.addDirectory(entryName + '/');
            if (!addDirectoryToArchive(writer, QDir(absDir), entryName + '/',
                                       storageRoots, inStorage, error))
                return false;
            continue;
        }
        if (info.fileName().compare(QString::fromLatin1(Bundle::ManifestName),
                                    Qt::CaseInsensitive) == 0)
            continue; // Never nest an old manifest inside a new bundle.
        QFile file(info.absoluteFilePath());
        if (!file.open(QIODevice::ReadOnly)) {
            if (error)
                *error = packagerTr("Cannot read \"%1\".")
                             .arg(info.absoluteFilePath());
            return false;
        }
        writer.addFile(entryName, file.readAll());
        file.close();
    }
    return true;
}

/// Plugin or package descriptor of @p dir (first *.json that declares one).
QString findDescriptor(const QDir &dir) {
    const QFileInfoList candidates =
        dir.entryInfoList(QStringList() << "*.json", QDir::Files, QDir::Name);
    for (const QFileInfo &candidate : candidates) {
        const QJsonObject object = readJsonObject(candidate.absoluteFilePath());
        if (isDescriptorObject(object))
            return candidate.fileName();
    }
    return QString();
}

/// Looks a dependency reference up in the descriptor index.
int resolveDependency(const QList<Descriptor> &descriptors,
                      const QHash<QString, int> &byUuid,
                      const QHash<QString, int> &byName, const QString &ref) {
    if (ref.isEmpty())
        return -1;
    if (byUuid.contains(ref))
        return byUuid.value(ref);
    if (byName.contains(ref))
        return byName.value(ref);
    // Legacy descriptors may prefix the reference; compare case-insensitively.
    for (int i = 0; i < descriptors.size(); ++i) {
        const Descriptor &desc = descriptors.at(i);
        if (desc.uuid.compare(ref, Qt::CaseInsensitive) == 0 ||
            desc.name.compare(ref, Qt::CaseInsensitive) == 0)
            return i;
    }
    return -1;
}

/// Builds the manifest entry of one descriptor.
WPluginPackager::Entry entryFrom(const Descriptor &desc,
                                 const QString &pluginsDir) {
    WPluginPackager::Entry entry;
    entry.key = desc.folder;
    entry.kind = desc.isContainer ? QString::fromLatin1(Bundle::KindPackage)
                                  : QString::fromLatin1(Bundle::KindPlugin);
    entry.folder = desc.folder;
    entry.descriptor = QStringLiteral("./") +
                       normalizedEntryPath(
                           QDir(pluginsDir).relativeFilePath(desc.absPath));
    entry.name = desc.name;
    entry.uuid = desc.uuid;
    entry.version = desc.version;
    entry.dependencies = desc.dependencies;
    entry.optionalDependencies = desc.optionalDependencies;
    return entry;
}

/// Parses the manifest of @p root into entries.
QList<WPluginPackager::Entry> parseManifest(const QJsonObject &root) {
    QList<WPluginPackager::Entry> entries;
    const QJsonArray array =
        root.value(QString::fromLatin1(Bundle::Entries)).toArray();
    for (const QJsonValue &value : array) {
        const QJsonObject object = value.toObject();
        WPluginPackager::Entry entry;
        entry.key = object.value(QString::fromLatin1(Bundle::Key)).toString();
        entry.kind = object.value(QString::fromLatin1(Bundle::Kind)).toString();
        entry.folder = object.value(QString::fromLatin1(Bundle::Folder)).toString();
        entry.descriptor =
            object.value(QString::fromLatin1(Bundle::Descriptor)).toString();
        entry.name = object.value(QString::fromLatin1(Bundle::Name)).toString();
        entry.uuid = object.value(QString::fromLatin1(Bundle::Uuid)).toString();
        entry.version =
            object.value(QString::fromLatin1(Bundle::Version)).toString();
        entry.dependencies = jsonStringList(
            object.value(QString::fromLatin1(Bundle::Dependencies)));
        entry.optionalDependencies = jsonStringList(
            object.value(QString::fromLatin1(Bundle::OptionalDependencies)));
        if (entry.folder.isEmpty())
            entry.folder = entry.key;
        entries << entry;
    }
    return entries;
}

/// Writes the manifest of @p entries into @p writer.
void writeManifest(QZipWriter &writer,
                   const QList<WPluginPackager::Entry> &entries) {
    QJsonObject manifest;
    manifest.insert(QString::fromLatin1(Bundle::Generator),
                    QStringLiteral("WPluginPackager"));
    manifest.insert(QString::fromLatin1(Bundle::FormatVersion),
                    Bundle::FormatVersionValue);
    manifest.insert(QString::fromLatin1(Bundle::CreatedAt),
                    QDateTime::currentDateTime().toString(Qt::ISODate));
    manifest.insert(
        QString::fromLatin1(Bundle::Excluded),
        QJsonArray() << QString::fromLatin1(Package::DirTemp)
                     << QString::fromLatin1(Package::DirLogs)
                     << QString::fromLatin1(Package::DirData)
                     << QString::fromLatin1(Package::DirConfig));

    QJsonArray array;
    for (const WPluginPackager::Entry &entry : entries) {
        QJsonObject object;
        object.insert(QString::fromLatin1(Bundle::Key), entry.key);
        object.insert(QString::fromLatin1(Bundle::Kind), entry.kind);
        object.insert(QString::fromLatin1(Bundle::Folder), entry.folder);
        object.insert(QString::fromLatin1(Bundle::Descriptor), entry.descriptor);
        object.insert(QString::fromLatin1(Bundle::Name), entry.name);
        object.insert(QString::fromLatin1(Bundle::Uuid), entry.uuid);
        object.insert(QString::fromLatin1(Bundle::Version), entry.version);
        object.insert(QString::fromLatin1(Bundle::Dependencies),
                      QJsonArray::fromStringList(entry.dependencies));
        object.insert(QString::fromLatin1(Bundle::OptionalDependencies),
                      QJsonArray::fromStringList(entry.optionalDependencies));
        array.append(object);
    }
    manifest.insert(QString::fromLatin1(Bundle::Entries), array);

    writer.addFile(
        QString::fromLatin1(Bundle::ManifestName),
        QJsonDocument(manifest).toJson(QJsonDocument::Indented));
}

} // namespace

QString WPluginPackager::pluginListFileName() {
    return QFileInfo(QString::fromLatin1(Plugins::ConfigPath)).fileName();
}

QString WPluginPackager::suggestedArchiveName(const QString &pluginDir) {
    QFileInfo info(pluginDir);
    QString name = info.fileName();
    if (name.isEmpty())
        name = QDir(pluginDir).dirName();
    if (name.isEmpty())
        name = QStringLiteral("plugin");
    return name + QStringLiteral(".zip");
}

QString WPluginPackager::suggestedArchivePath(const QString &pluginDir) {
    QFileInfo info(pluginDir);
    return QDir(info.absolutePath()).filePath(suggestedArchiveName(pluginDir));
}

WPluginPackager::Result WPluginPackager::exportPlugin(const QString &pluginDir,
                                                      const QString &zipFile) {
    return exportPlugins(QStringList() << pluginDir, zipFile);
}

WPluginPackager::Result WPluginPackager::exportPlugins(
    const QStringList &pluginDirs, const QString &zipFile) {
    Result result;
    if (zipFile.isEmpty()) {
        result.error = packagerTr("No target archive was given.");
        return result;
    }
    QStringList folders;
    for (const QString &dir : pluginDirs) {
        const QFileInfo info(dir);
        if (!info.isDir()) {
            result.error = packagerTr("\"%1\" is not a directory.").arg(dir);
            return result;
        }
        folders << QDir(dir).absolutePath();
    }
    if (folders.isEmpty()) {
        result.error = packagerTr("No plugin directory was given.");
        return result;
    }

    const QFileInfo zipInfo(zipFile);
    if (!zipInfo.absolutePath().isEmpty())
        QDir().mkpath(zipInfo.absolutePath());

    QZipWriter writer(zipFile);
    if (!writer.isWritable()) {
        result.error =
            packagerTr("Cannot write the archive \"%1\".").arg(zipFile);
        return result;
    }
    writer.setCompressionPolicy(QZipWriter::AutoCompress);

    for (const QString &folder : std::as_const(folders)) {
        const QFileInfo info(folder);
        const QString root = info.fileName();
        if (root.isEmpty()) {
            result.error = packagerTr("Cannot derive a name from \"%1\".")
                               .arg(folder);
            return result;
        }
        writer.addDirectory(root + '/');
        if (!addDirectoryToArchive(writer, QDir(folder), root + '/',
                                   QStringList(), false, &result.error)) {
            writer.close();
            QFile::remove(zipFile);
            return result;
        }
        result.entries << root;
        result.plugins << root;
    }
    writer.close();
    if (writer.status() != QZipWriter::NoError) {
        result.error = packagerTr("The archive \"%1\" is incomplete.").arg(zipFile);
        QFile::remove(zipFile);
        return result;
    }
    result.ok = true;
    return result;
}

WPluginPackager::Result WPluginPackager::exportBundle(
    const QString &pluginsDir, const QStringList &folders,
    const QString &zipFile, bool includeDependencies) {
    Result result;
    if (zipFile.isEmpty()) {
        result.error = packagerTr("No target archive was given.");
        return result;
    }
    if (!QFileInfo(pluginsDir).isDir()) {
        result.error =
            packagerTr("\"%1\" is not a plugins directory.").arg(pluginsDir);
        return result;
    }

    // Every descriptor below the plugins directory is the dependency index.
    QList<Descriptor> descriptors;
    QStringList storageRoots;
    scanDescriptors(pluginsDir, pluginsDir, descriptors, storageRoots);

    // Normalize the selected top-level folders and reject unknown ones.
    QStringList selected;
    for (const QString &folder : folders) {
        const QString name = QFileInfo(folder).fileName();
        if (name.isEmpty())
            continue;
        bool known = false;
        for (const Descriptor &desc : std::as_const(descriptors)) {
            if (desc.folder.compare(name, Qt::CaseInsensitive) == 0) {
                known = true;
                break;
            }
        }
        if (!known) {
            result.error = packagerTr(
                               "\"%1\" does not hold a plugin or package "
                               "descriptor.")
                               .arg(name);
            return result;
        }
        if (!selected.contains(name))
            selected << name;
    }
    if (selected.isEmpty()) {
        result.error = packagerTr("No plugin or package folder was selected.");
        return result;
    }

    // Resolve the dependency closure over the whole plugins directory.
    QHash<QString, int> byUuid;
    QHash<QString, int> byName;
    for (int i = 0; i < descriptors.size(); ++i) {
        const Descriptor &desc = descriptors.at(i);
        if (!desc.uuid.isEmpty())
            byUuid.insert(desc.uuid, i);
        if (!desc.name.isEmpty())
            byName.insert(desc.name, i);
    }

    bool changed = true;
    while (changed) {
        changed = false;
        for (const Descriptor &desc : std::as_const(descriptors)) {
            if (!selected.contains(desc.folder))
                continue;
            for (const QString &ref : desc.dependencies) {
                if (!includeDependencies)
                    break;
                const int index =
                    resolveDependency(descriptors, byUuid, byName, ref);
                if (index < 0) {
                    const QString warning =
                        packagerTr("Dependency \"%1\" of \"%2\" is not "
                                   "installed and cannot be bundled.")
                            .arg(ref, desc.name);
                    if (!result.warnings.contains(warning))
                        result.warnings << warning;
                    continue;
                }
                const QString dependencyFolder = descriptors.at(index).folder;
                if (!selected.contains(dependencyFolder)) {
                    selected << dependencyFolder;
                    changed = true;
                }
            }
        }
    }

    // One manifest entry per descriptor, sorted deterministically.
    QList<Entry> manifestEntries;
    for (const Descriptor &desc : std::as_const(descriptors)) {
        if (selected.contains(desc.folder))
            manifestEntries << entryFrom(desc, pluginsDir);
    }
    std::sort(manifestEntries.begin(), manifestEntries.end(),
              [](const Entry &left, const Entry &right) {
                  if (left.folder != right.folder)
                      return left.folder < right.folder;
                  return left.descriptor < right.descriptor;
              });

    const QFileInfo zipInfo(zipFile);
    if (!zipInfo.absolutePath().isEmpty())
        QDir().mkpath(zipInfo.absolutePath());

    QZipWriter writer(zipFile);
    if (!writer.isWritable()) {
        result.error =
            packagerTr("Cannot write the archive \"%1\".").arg(zipFile);
        return result;
    }
    writer.setCompressionPolicy(QZipWriter::AutoCompress);

    QStringList selectedFolders = selected;
    selectedFolders.sort();
    for (const QString &folder : std::as_const(selectedFolders)) {
        const QDir dir(QDir(pluginsDir).filePath(folder));
        if (!dir.exists()) {
            result.error =
                packagerTr("The folder \"%1\" does not exist.").arg(folder);
            writer.close();
            QFile::remove(zipFile);
            return result;
        }
        writer.addDirectory(folder + '/');
        if (!addDirectoryToArchive(writer, dir, folder + '/', storageRoots,
                                   false, &result.error)) {
            writer.close();
            QFile::remove(zipFile);
            return result;
        }
        result.entries << folder;
        result.plugins << folder;
    }

    writeManifest(writer, manifestEntries);

    writer.close();
    if (writer.status() != QZipWriter::NoError) {
        result.error = packagerTr("The archive \"%1\" is incomplete.").arg(zipFile);
        QFile::remove(zipFile);
        return result;
    }

    result.manifest = manifestEntries;
    result.ok = true;
    return result;
}

WPluginPackager::Result WPluginPackager::extractArchive(const QString &zipFile,
                                                        const QString &targetDir) {
    Result result;
    if (!QFileInfo::exists(zipFile)) {
        result.error =
            packagerTr("The archive \"%1\" does not exist.").arg(zipFile);
        return result;
    }
    QZipReader reader(zipFile);
    if (!reader.isReadable()) {
        result.error =
            packagerTr("Cannot read the archive \"%1\".").arg(zipFile);
        return result;
    }

    const QList<QZipReader::FileInfo> entries = reader.fileInfoList();
    QSet<QString> topLevel;
    for (const QZipReader::FileInfo &entry : entries) {
        const QString path = normalizedEntryPath(entry.filePath);
        // Refuse an archive that would write outside the target directory
        // instead of extracting the parts of it that happen to be safe.
        if (!isSafeRelativePath(path)) {
            result.error = packagerTr("\"%1\" escapes the target directory.")
                               .arg(entry.filePath);
            reader.close();
            return result;
        }
        const QString top = path.section('/', 0, 0);
        if (!top.isEmpty())
            topLevel.insert(top);
    }

    QDir target(targetDir);
    if (!target.exists() && !QDir().mkpath(targetDir)) {
        result.error =
            packagerTr("Cannot create the directory \"%1\".").arg(targetDir);
        reader.close();
        return result;
    }

    for (const QZipReader::FileInfo &entry : entries) {
        if (entry.isSymLink)
            continue; // Never recreate a link, it could point anywhere.
        const QString path = normalizedEntryPath(entry.filePath);
        const QString outPath = target.filePath(path);
        if (entry.isDir) {
            QDir().mkpath(outPath);
            continue;
        }
        const QString parent = QFileInfo(outPath).absolutePath();
        if (!QDir().mkpath(parent)) {
            result.error =
                packagerTr("Cannot create the directory \"%1\".").arg(parent);
            reader.close();
            return result;
        }
        QFile out(outPath);
        if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            result.error =
                packagerTr("Cannot write \"%1\".").arg(outPath);
            reader.close();
            return result;
        }
        out.write(reader.fileData(entry.filePath));
        out.close();
    }
    reader.close();

    QStringList tops = topLevel.values();
    tops.sort();
    result.entries = tops;
    result.ok = true;
    return result;
}

WPluginPackager::Result WPluginPackager::inspectArchive(const QString &zipFile,
                                                        const QString &pluginsDir) {
    Result result;
    if (!QFileInfo::exists(zipFile)) {
        result.error =
            packagerTr("The archive \"%1\" does not exist.").arg(zipFile);
        return result;
    }
    QZipReader reader(zipFile);
    if (!reader.isReadable()) {
        result.error =
            packagerTr("Cannot read the archive \"%1\".").arg(zipFile);
        return result;
    }

    const QString manifestName(QString::fromLatin1(Bundle::ManifestName));
    QSet<QString> topLevel;
    QString manifestText;
    const QList<QZipReader::FileInfo> entries = reader.fileInfoList();
    for (const QZipReader::FileInfo &entry : entries) {
        const QString path = normalizedEntryPath(entry.filePath);
        if (!isSafeRelativePath(path)) {
            result.error = packagerTr("\"%1\" escapes the target directory.")
                               .arg(entry.filePath);
            reader.close();
            return result;
        }
        const QString top = path.section('/', 0, 0);
        if (!top.isEmpty() &&
            top.compare(manifestName, Qt::CaseInsensitive) != 0)
            topLevel.insert(top);
        if (path.compare(manifestName, Qt::CaseInsensitive) == 0 && !entry.isDir)
            manifestText = QString::fromUtf8(reader.fileData(entry.filePath));
    }
    reader.close();

    QStringList tops = topLevel.values();
    tops.sort();
    result.entries = tops;

    const bool havePluginsDir =
        !pluginsDir.isEmpty() && QFileInfo(pluginsDir).isDir();
    if (havePluginsDir) {
        for (const QString &entry : std::as_const(result.entries)) {
            if (QFileInfo::exists(QDir(pluginsDir).filePath(entry)))
                result.conflicts << entry;
        }
    }

    if (manifestText.isEmpty()) {
        result.warnings << packagerTr(
            "The archive has no bundle manifest; only its folders will be "
            "installed.");
        result.ok = true;
        return result;
    }

    const QJsonObject root =
        QJsonDocument::fromJson(manifestText.toUtf8()).object();
    if (root.isEmpty()) {
        result.error = packagerTr("The bundle manifest is not valid JSON.");
        return result;
    }
    const int format =
        root.value(QString::fromLatin1(Bundle::FormatVersion)).toInt(0);
    if (format > Bundle::FormatVersionValue) {
        result.error =
            packagerTr("The bundle format %1 is newer than the supported "
                       "format %2.")
                .arg(format)
                .arg(Bundle::FormatVersionValue);
        return result;
    }

    result.manifestJson = manifestText;
    result.manifest = parseManifest(root);

    if (havePluginsDir && !result.manifest.isEmpty()) {
        QList<Descriptor> descriptors;
        QStringList storageRoots;
        scanDescriptors(pluginsDir, pluginsDir, descriptors, storageRoots);

        QStringList installedRefs;
        for (const Descriptor &desc : std::as_const(descriptors)) {
            if (!desc.uuid.isEmpty())
                installedRefs << desc.uuid;
            if (!desc.name.isEmpty())
                installedRefs << desc.name;
        }
        QStringList bundledRefs;
        for (const Entry &entry : std::as_const(result.manifest)) {
            if (!entry.uuid.isEmpty())
                bundledRefs << entry.uuid;
            if (!entry.name.isEmpty())
                bundledRefs << entry.name;
        }

        for (const Entry &entry : std::as_const(result.manifest)) {
            // A dependency is satisfied when it is installed already or when
            // the bundle itself contains it.
            for (const QString &dependency : entry.dependencies) {
                if (installedRefs.contains(dependency) ||
                    bundledRefs.contains(dependency))
                    continue;
                if (!result.missingDependencies.contains(dependency))
                    result.missingDependencies << dependency;
            }

            // Report a version change of a descriptor that is already there.
            if (entry.version.isEmpty())
                continue;
            QString bundledPath = entry.descriptor;
            if (bundledPath.startsWith(QStringLiteral("./")))
                bundledPath = bundledPath.mid(2);
            bundledPath = normalizedEntryPath(bundledPath);
            for (const Descriptor &desc : std::as_const(descriptors)) {
                const QString installedPath = normalizedEntryPath(
                    QDir(pluginsDir).relativeFilePath(desc.absPath));
                if (installedPath.compare(bundledPath, Qt::CaseInsensitive) != 0)
                    continue;
                if (!desc.version.isEmpty() && desc.version != entry.version) {
                    result.warnings << packagerTr(
                        "\"%1\" is installed as version %2; the bundle carries "
                        "version %3.")
                        .arg(entry.descriptor, desc.version, entry.version);
                }
                break;
            }
        }
    }

    result.ok = true;
    return result;
}

WPluginPackager::Result WPluginPackager::importPlugin(
    const QString &zipFile, const QString &pluginsDir) {
    return importPlugin(zipFile, pluginsDir, ImportOptions());
}

WPluginPackager::Result WPluginPackager::importPlugin(
    const QString &zipFile, const QString &pluginsDir,
    const ImportOptions &options) {
    Result result;
    if (!QFileInfo(pluginsDir).isDir()) {
        result.error =
            packagerTr("\"%1\" is not a plugins directory.").arg(pluginsDir);
        return result;
    }

    Result info = inspectArchive(zipFile, pluginsDir);
    if (!info.ok)
        return info;

    // Conflicts are checked before extracting so a refused import leaves the
    // plugins directory untouched.
    if (!info.conflicts.isEmpty() && !options.overwrite) {
        result.conflicts = info.conflicts;
        result.error = packagerTr(
                           "These folders already exist: %1. Enable overwrite "
                           "to replace them.")
                           .arg(info.conflicts.join(QStringLiteral(", ")));
        return result;
    }

    Result extracted = extractArchive(zipFile, pluginsDir);
    if (!extracted.ok)
        return extracted;

    if (options.removeManifest)
        QFile::remove(
            QDir(pluginsDir).filePath(QString::fromLatin1(Bundle::ManifestName)));

    const QString listPath =
        QDir(pluginsDir).filePath(pluginListFileName());
    QJsonObject root = readJsonObject(listPath);
    QJsonObject plugins = root.value(QString::fromLatin1(Plugins::Plugins))
                              .toObject();

    for (const QString &entry : std::as_const(extracted.entries)) {
        if (entry.compare(QString::fromLatin1(Bundle::ManifestName),
                          Qt::CaseInsensitive) == 0)
            continue;
        const QFileInfo pathInfo(QDir(pluginsDir).filePath(entry));
        if (!pathInfo.isDir()) {
            result.warnings << packagerTr(
                "\"%1\" is a file, not a plugin folder; it was kept as is.")
                .arg(entry);
            continue;
        }
        const QString descriptor = findDescriptor(QDir(pathInfo.absoluteFilePath()));
        if (descriptor.isEmpty()) {
            result.warnings << packagerTr(
                "\"%1\" holds no plugin or package descriptor.")
                .arg(entry);
            continue;
        }
        const QString relative =
            QStringLiteral("./%1/%2").arg(entry, descriptor);
        if (result.descriptor.isEmpty())
            result.descriptor = relative;
        result.plugins << entry;
        if (plugins.contains(entry))
            continue; // Already known: keep its entry as it is.
        QJsonObject node;
        node.insert(QString::fromLatin1(Plugins::PluginConfigPath), relative);
        plugins.insert(entry, node);
    }

    root.insert(QString::fromLatin1(Plugins::Plugins), plugins);
    QFile file(listPath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate |
                   QIODevice::Text)) {
        result.error =
            packagerTr("Cannot update the plugin list \"%1\".").arg(listPath);
        return result;
    }
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    file.close();

    result.entries = extracted.entries;
    result.manifest = info.manifest;
    result.manifestJson = info.manifestJson;
    result.conflicts = info.conflicts;
    result.missingDependencies = info.missingDependencies;
    result.warnings << info.warnings;
    result.ok = true;
    return result;
}

} // namespace we
