// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2026 Prism Launcher contributors
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

class Resource;

struct ModFolder {
    QString id;
    QString name;
    QString parentId;
};

/**
 * Stores the virtual folder tree of a single instance's mods page and the
 * membership of mods in those folders.
 *
 * Mod files are never moved: the organization is purely metadata, saved in
 * `<instanceRoot>/mod-folders.json`.
 */
class ModFolderOrganization {
   public:
    static constexpr const char* POOL_SCOPE = "__pool__";

    explicit ModFolderOrganization(QString filePath);

    bool load();
    bool save() const;

    const QString& filePath() const { return m_filePath; }

    const QList<ModFolder>& folders() const { return m_folders; }
    bool hasFolder(const QString& id) const;
    const ModFolder* folder(const QString& id) const;
    QString folderName(const QString& id) const;

    /// Direct children of `parentId` (empty parentId means top-level folders).
    QStringList childIds(const QString& parentId) const;
    /// `folderId` and all its descendants.
    QStringList subtreeIds(const QString& folderId) const;
    /// True when `folderId` is strictly inside `ancestorId`.
    bool isDescendant(const QString& folderId, const QString& ancestorId) const;

    bool isNameAvailable(const QString& parentId, const QString& name, const QString& ignoreId = {}) const;
    QString uniqueName(const QString& parentId, const QString& desired) const;

    QString createFolder(const QString& name, const QString& parentId = {});
    bool renameFolder(const QString& id, const QString& name);
    bool moveFolder(const QString& id, const QString& newParentId);
    /// Moves `id` to the same parent as `targetId` and places it directly
    /// before (below=false) or after (below=true) the target sibling.
    bool moveFolderRelative(const QString& id, const QString& targetId, bool below);
    /// Deletes the folder and all of its subfolders. Returns the removed folder ids.
    /// Assignments pointing at the removed folders are dropped. Mods themselves are
    /// handled by the caller.
    QStringList deleteFolder(const QString& id);

    /// Stable membership keys for a resource. The metadata key survives file
    /// renames (e.g. updates), the file key is used for mods without metadata.
    static QString normalizedFileName(const Resource& resource);
    static QString fileKey(const Resource& resource);
    static QString metadataKey(const Resource& resource);

    /// Returns the folder id of the mod, or an empty string when it is in the pool.
    /// Migrates filename-based assignments to metadata-based ones when possible.
    QString folderForResource(const Resource& resource);

    /// Assigns the mod to `folderId`. An empty or unknown id puts it in the pool.
    void assignResource(const Resource& resource, const QString& folderId);
    /// Removes all stored assignments for this resource.
    void forgetResource(const Resource& resource);

    QString selectedScope() const { return m_selectedScope; }
    void setSelectedScope(const QString& scope);

    /// Removes assignments pointing at non-existent folders.
    void pruneInvalidAssignments();

   private:
    QString m_filePath;
    QList<ModFolder> m_folders;
    QHash<QString, QString> m_assignments;
    // "" = all mods, POOL_SCOPE = uncategorized, otherwise a folder id
    QString m_selectedScope;
};
