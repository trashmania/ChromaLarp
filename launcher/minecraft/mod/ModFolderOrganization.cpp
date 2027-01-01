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

#include "ModFolderOrganization.h"

#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUuid>
#include <QSet>
#include <algorithm>

#include "Json.h"
#include "minecraft/mod/Resource.h"

namespace {
QString normalizedName(QString fileName)
{
    if (fileName.endsWith(".disabled")) {
        fileName.chop(9);
    }
    return fileName;
}
}  // namespace

ModFolderOrganization::ModFolderOrganization(QString filePath) : m_filePath(std::move(filePath)) {}

bool ModFolderOrganization::load()
{
    m_folders.clear();
    m_assignments.clear();
    m_selectedScope.clear();

    QFile file(m_filePath);
    if (!file.exists()) {
        return true;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning() << "Failed to open mod folder organization file:" << m_filePath;
        return false;
    }

    QJsonParseError parseError;
    const auto doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        qWarning() << "Failed to parse mod folder organization file:" << m_filePath << parseError.errorString();
        return false;
    }

    const auto root = doc.object();

    QHash<QString, ModFolder> byId;
    for (const auto& value : root.value("folders").toArray()) {
        if (!value.isObject()) {
            continue;
        }
        const auto obj = value.toObject();
        ModFolder folder{ .id = obj.value("id").toString(),
                          .name = obj.value("name").toString().trimmed(),
                          .parentId = obj.value("parent").toString() };
        if (folder.id.isEmpty() || folder.name.isEmpty() || byId.contains(folder.id)) {
            continue;
        }
        byId.insert(folder.id, folder);
    }

    // Drop invalid parents and resolve cycles defensively.
    for (auto& folder : byId) {
        if (!folder.parentId.isEmpty() && (!byId.contains(folder.parentId) || folder.parentId == folder.id)) {
            folder.parentId.clear();
        }
    }
    for (auto it = byId.begin(); it != byId.end(); ++it) {
        QSet<QString> seen;
        QString current = it.key();
        while (!current.isEmpty()) {
            if (seen.contains(current)) {
                it->parentId.clear();
                break;
            }
            seen.insert(current);
            const auto parent = byId.value(current).parentId;
            if (parent == it.key()) {
                it->parentId.clear();
                break;
            }
            current = parent;
        }
    }

    // Preserve the file's ordering where possible.
    for (const auto& value : root.value("folders").toArray()) {
        const auto id = value.toObject().value("id").toString();
        if (byId.contains(id)) {
            m_folders.append(byId.take(id));
        }
    }
    // Add any remaining folders (should not happen, but never lose data).
    for (const auto& folder : byId) {
        m_folders.append(folder);
    }

    const auto assignments = root.value("assignments").toObject();
    for (auto it = assignments.constBegin(); it != assignments.constEnd(); ++it) {
        if (!it.value().isString()) {
            continue;
        }
        const auto folderId = it.value().toString();
        if (!folderId.isEmpty() && hasFolder(folderId)) {
            m_assignments.insert(it.key(), folderId);
        }
    }

    m_selectedScope = root.value("selectedFolder").toString();
    if (m_selectedScope != POOL_SCOPE && !m_selectedScope.isEmpty() && !hasFolder(m_selectedScope)) {
        m_selectedScope.clear();
    }

    return true;
}

bool ModFolderOrganization::save() const
{
    QJsonArray foldersArray;
    for (const auto& folder : m_folders) {
        QJsonObject obj;
        obj.insert("id", folder.id);
        obj.insert("name", folder.name);
        if (!folder.parentId.isEmpty()) {
            obj.insert("parent", folder.parentId);
        }
        foldersArray.append(obj);
    }

    QJsonObject assignmentsObject;
    for (auto it = m_assignments.constBegin(); it != m_assignments.constEnd(); ++it) {
        assignmentsObject.insert(it.key(), it.value());
    }

    QJsonObject root;
    root.insert("version", 1);
    root.insert("folders", foldersArray);
    root.insert("assignments", assignmentsObject);
    if (!m_selectedScope.isEmpty()) {
        root.insert("selectedFolder", m_selectedScope);
    }

    auto result = Json::write(root, m_filePath);
    if (!result) {
        qWarning() << "Failed to save mod folder organization file:" << m_filePath << result.error();
        return false;
    }
    return true;
}

bool ModFolderOrganization::hasFolder(const QString& id) const
{
    return std::ranges::any_of(m_folders, [&id](const ModFolder& folder) { return folder.id == id; });
}

const ModFolder* ModFolderOrganization::folder(const QString& id) const
{
    for (const auto& folder : m_folders) {
        if (folder.id == id) {
            return &folder;
        }
    }
    return nullptr;
}

QString ModFolderOrganization::folderName(const QString& id) const
{
    if (const auto* f = folder(id)) {
        return f->name;
    }
    return {};
}

QStringList ModFolderOrganization::childIds(const QString& parentId) const
{
    QStringList result;
    for (const auto& folder : m_folders) {
        if (folder.parentId == parentId) {
            result.append(folder.id);
        }
    }
    return result;
}

QStringList ModFolderOrganization::subtreeIds(const QString& folderId) const
{
    QStringList result;
    if (!hasFolder(folderId)) {
        return result;
    }
    QStringList queue{ folderId };
    while (!queue.isEmpty()) {
        const auto current = queue.takeFirst();
        result.append(current);
        for (const auto& folder : m_folders) {
            if (folder.parentId == current) {
                queue.append(folder.id);
            }
        }
    }
    return result;
}

bool ModFolderOrganization::isDescendant(const QString& folderId, const QString& ancestorId) const
{
    if (folderId.isEmpty() || ancestorId.isEmpty()) {
        return false;
    }
    QSet<QString> seen;
    auto* current = folder(folderId);
    while (current != nullptr && !seen.contains(current->id)) {
        seen.insert(current->id);
        if (current->parentId == ancestorId) {
            return true;
        }
        current = folder(current->parentId);
    }
    return false;
}

bool ModFolderOrganization::isNameAvailable(const QString& parentId, const QString& name, const QString& ignoreId) const
{
    for (const auto& folder : m_folders) {
        if (folder.id != ignoreId && folder.parentId == parentId && folder.name.compare(name, Qt::CaseInsensitive) == 0) {
            return false;
        }
    }
    return true;
}

QString ModFolderOrganization::uniqueName(const QString& parentId, const QString& desired) const
{
    const auto base = desired.trimmed().isEmpty() ? QStringLiteral("New Folder") : desired.trimmed();
    if (isNameAvailable(parentId, base)) {
        return base;
    }
    for (int i = 2;; ++i) {
        const auto candidate = QStringLiteral("%1 %2").arg(base).arg(i);
        if (isNameAvailable(parentId, candidate)) {
            return candidate;
        }
    }
}

QString ModFolderOrganization::createFolder(const QString& name, const QString& parentId)
{
    if (!parentId.isEmpty() && !hasFolder(parentId)) {
        return {};
    }
    ModFolder folder{ .id = QUuid::createUuid().toString(QUuid::WithoutBraces),
                      .name = name.trimmed(),
                      .parentId = parentId };
    if (folder.name.isEmpty()) {
        folder.name = uniqueName(parentId, QStringLiteral("New Folder"));
    }
    m_folders.append(folder);
    save();
    return folder.id;
}

bool ModFolderOrganization::renameFolder(const QString& id, const QString& name)
{
    auto* target = const_cast<ModFolder*>(folder(id));
    if (target == nullptr) {
        return false;
    }
    const auto trimmed = name.trimmed();
    if (trimmed.isEmpty() || !isNameAvailable(target->parentId, trimmed, id)) {
        return false;
    }
    if (target->name == trimmed) {
        return true;
    }
    target->name = trimmed;
    save();
    return true;
}

bool ModFolderOrganization::moveFolder(const QString& id, const QString& newParentId)
{
    auto* target = const_cast<ModFolder*>(folder(id));
    if (target == nullptr) {
        return false;
    }
    if (!newParentId.isEmpty() && !hasFolder(newParentId)) {
        return false;
    }
    if (newParentId == id || isDescendant(newParentId, id)) {
        return false;
    }
    if (target->parentId == newParentId) {
        return false;
    }
    // Move the entry to the end of the global list so it also becomes the last
    // child of the new parent (the list order is the persisted sibling order).
    ModFolder moved = *target;
    moved.parentId = newParentId;
    m_folders.removeIf([&id](const ModFolder& folder) { return folder.id == id; });
    m_folders.append(std::move(moved));
    save();
    return true;
}

bool ModFolderOrganization::moveFolderRelative(const QString& id, const QString& targetId, bool below)
{
    if (id.isEmpty() || targetId.isEmpty() || id == targetId) {
        return false;
    }
    const auto* moving = folder(id);
    const auto* target = folder(targetId);
    if (moving == nullptr || target == nullptr) {
        return false;
    }
    const QString newParentId = target->parentId;
    if (!newParentId.isEmpty() && !hasFolder(newParentId)) {
        return false;
    }
    if (newParentId == id || isDescendant(newParentId, id)) {
        return false;
    }

    ModFolder moved = *moving;
    moved.parentId = newParentId;
    m_folders.removeIf([&id](const ModFolder& folder) { return folder.id == id; });

    int targetIndex = -1;
    for (int i = 0; i < m_folders.size(); ++i) {
        if (m_folders.at(i).id == targetId) {
            targetIndex = i;
            break;
        }
    }
    if (targetIndex < 0) {
        return false;
    }
    m_folders.insert(below ? targetIndex + 1 : targetIndex, std::move(moved));
    save();
    return true;
}

QStringList ModFolderOrganization::deleteFolder(const QString& id)
{
    const auto* target = folder(id);
    if (target == nullptr) {
        return {};
    }
    const auto parentId = target->parentId;
    const auto removed = subtreeIds(id);
    const QSet<QString> removedSet(removed.begin(), removed.end());

    m_folders.removeIf([&removedSet](const ModFolder& folder) { return removedSet.contains(folder.id); });
    for (auto it = m_assignments.begin(); it != m_assignments.end();) {
        if (removedSet.contains(it.value())) {
            it = m_assignments.erase(it);
        } else {
            ++it;
        }
    }

    if (removedSet.contains(m_selectedScope)) {
        m_selectedScope = hasFolder(parentId) ? parentId : QString();
    }
    save();
    return removed;
}

QString ModFolderOrganization::normalizedFileName(const Resource& resource)
{
    return normalizedName(resource.fileinfo().fileName());
}

QString ModFolderOrganization::fileKey(const Resource& resource)
{
    return QStringLiteral("f:") + normalizedFileName(resource);
}

QString ModFolderOrganization::metadataKey(const Resource& resource)
{
    const auto meta = resource.metadata();
    if (!meta || meta->slug.isEmpty() || meta->projectId.isNull()) {
        return {};
    }
    return QStringLiteral("m:%1:%2").arg(static_cast<int>(meta->provider)).arg(meta->projectId.toString());
}

QString ModFolderOrganization::folderForResource(const Resource& resource)
{
    const auto metaKey = metadataKey(resource);
    const auto fileKey = ModFolderOrganization::fileKey(resource);
    QString folderId;
    bool changed = false;

    if (!metaKey.isEmpty()) {
        if (const auto it = m_assignments.constFind(metaKey); it != m_assignments.constEnd()) {
            folderId = it.value();
        } else if (const auto fit = m_assignments.constFind(fileKey); fit != m_assignments.constEnd()) {
            // A mod that was organized before metadata became available: migrate.
            folderId = fit.value();
            m_assignments.remove(fileKey);
            if (hasFolder(folderId)) {
                m_assignments.insert(metaKey, folderId);
            } else {
                folderId.clear();
            }
            changed = true;
        }
    } else if (const auto fit = m_assignments.constFind(fileKey); fit != m_assignments.constEnd()) {
        folderId = fit.value();
    }

    if (!folderId.isEmpty() && !hasFolder(folderId)) {
        m_assignments.remove(metaKey.isEmpty() ? fileKey : metaKey);
        folderId.clear();
        changed = true;
    }

    if (changed) {
        save();
    }
    return folderId;
}

void ModFolderOrganization::assignResource(const Resource& resource, const QString& folderId)
{
    const auto metaKey = metadataKey(resource);
    const auto fileKey = ModFolderOrganization::fileKey(resource);
    const auto target = folderId.isEmpty() || !hasFolder(folderId) ? QString() : folderId;

    m_assignments.remove(fileKey);
    if (!metaKey.isEmpty()) {
        m_assignments.remove(metaKey);
    }

    if (!target.isEmpty()) {
        m_assignments.insert(metaKey.isEmpty() ? fileKey : metaKey, target);
    }
    save();
}

void ModFolderOrganization::forgetResource(const Resource& resource)
{
    const auto metaKey = metadataKey(resource);
    const auto fileKey = ModFolderOrganization::fileKey(resource);
    bool changed = false;
    changed |= m_assignments.remove(metaKey) > 0;
    changed |= m_assignments.remove(fileKey) > 0;
    if (changed) {
        save();
    }
}

void ModFolderOrganization::setSelectedScope(const QString& scope)
{
    auto normalized = scope;
    if (normalized != POOL_SCOPE && !normalized.isEmpty() && !hasFolder(normalized)) {
        normalized.clear();
    }
    if (m_selectedScope == normalized) {
        return;
    }
    m_selectedScope = normalized;
    save();
}

void ModFolderOrganization::pruneInvalidAssignments()
{
    bool changed = false;
    for (auto it = m_assignments.begin(); it != m_assignments.end();) {
        if (!hasFolder(it.value())) {
            it = m_assignments.erase(it);
            changed = true;
        } else {
            ++it;
        }
    }
    if (changed) {
        save();
    }
}
