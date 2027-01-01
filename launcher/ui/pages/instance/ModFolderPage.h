// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (c) 2022 Jamie Mansfield <jmansfield@cadixdev.org>
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
 *  Copyright (C) 2022 TheKodeToad <TheKodeToad@proton.me>
 *  Copyright (c) 2023 Trial97 <alexandru.tripon97@gmail.com>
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
 *
 * This file incorporates work covered by the following copyright and
 * permission notice:
 *
 *      Copyright 2013-2021 MultiMC Contributors
 *
 *      Licensed under the Apache License, Version 2.0 (the "License");
 *      you may not use this file except in compliance with the License.
 *      You may obtain a copy of the License at
 *
 *          http://www.apache.org/licenses/LICENSE-2.0
 *
 *      Unless required by applicable law or agreed to in writing, software
 *      distributed under the License is distributed on an "AS IS" BASIS,
 *      WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *      See the License for the specific language governing permissions and
 *      limitations under the License.
 */

#pragma once

#include <QPointer>
#include <QSet>
#include <QTreeWidget>
#include <memory>

#include "ExternalResourcesPage.h"
#include "minecraft/mod/ModFolderOrganization.h"
#include "ui/dialogs/ResourceDownloadDialog.h"

class ModFolderPage;
class ModFolderModel;
class Mod;
class QAction;
class QToolButton;

namespace ModFolderPageMime {
inline constexpr const char* ModIds = "application/x-prism-mod-ids";
inline constexpr const char* FolderId = "application/x-prism-mod-folder-id";
}  // namespace ModFolderPageMime

enum class ModFolderItemKind : int {
    All = 0,
    Pool = 1,
    Folder = 2,
};

namespace ModFolderItemRoles {
inline constexpr int Kind = Qt::UserRole;
inline constexpr int FolderId = Qt::UserRole + 1;
inline constexpr int PreviousCheckState = Qt::UserRole + 2;
}  // namespace ModFolderItemRoles

/// Tree widget used for the virtual folder panel. Handles drag & drop of mods
/// from the mod list and of folders within the tree.
class ModFolderTreeWidget : public QTreeWidget {
   public:
    explicit ModFolderTreeWidget(ModFolderPage* page, QWidget* parent = nullptr);
    void clearDropTarget() { setDropTarget(nullptr); }

   protected:
    void startDrag(Qt::DropActions supportedActions) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dragLeaveEvent(QDragLeaveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

   private:
    enum class DropPlacement {
        On,
        Above,
        Below,
    };

    ModFolderPage* m_page;
    QTreeWidgetItem* m_dropTarget = nullptr;
    DropPlacement m_dropPlacement = DropPlacement::On;

    void setDropTarget(QTreeWidgetItem* item, DropPlacement placement = DropPlacement::On);
    DropPlacement dropPlacementFor(QTreeWidgetItem* item, const QPoint& pos) const;
    QString folderIdForItem(QTreeWidgetItem* item) const;
    bool folderDropTarget(QTreeWidgetItem* item, QString* newParentId) const;
};

class ModFolderPage : public ExternalResourcesPage {
    Q_OBJECT

    inline bool handleNoModLoader();

   public:
    explicit ModFolderPage(MinecraftInstance* inst, ModFolderModel* model, QWidget* parent = nullptr);
    virtual ~ModFolderPage() = default;

    void setFilter(const QString& filter) { m_fileSelectionFilter = filter; }

    virtual QString displayName() const override { return tr("Mods"); }
    virtual QIcon icon() const override { return QIcon::fromTheme("loadermods"); }
    virtual QString id() const override { return "mods"; }
    virtual QString helpPage() const override { return "Loader-mods"; }

    virtual bool shouldDisplay() const override;

    /* Folder panel API, used by ModFolderTreeWidget */
    QString folderParentId(const QString& folderId) const;
    bool canMoveFolder(const QString& folderId, const QString& newParentId) const;
    bool canReorderFolder(const QString& folderId, const QString& targetFolderId) const;
    bool isFolderDescendantOf(const QString& folderId, const QString& ancestorId) const;
    void handleModDrop(const QStringList& resourceIds, const QString& targetFolderId);
    bool handleFolderDrop(const QString& folderId, const QString& newParentId);
    bool handleFolderReorder(const QString& folderId, const QString& targetFolderId, bool below);
    void createFolder(const QString& parentId = {});
    void renameFolder(const QString& folderId);
    void deleteFolder(const QString& folderId);
    void renameCurrentFolder();
    void deleteCurrentFolder();

   public slots:
    void updateFrame(const QModelIndex& current) override;
    void updateActions() override;
    void updateCounts() override;

   private slots:
    void removeItems(const QItemSelection& selection) override;

    void downloadMods();
    void downloadDialogFinished(int result);
    void updateMods(bool includeDeps = false, std::vector<ModPlatform::IndexedVersionType> releaseTypes = {});
    void deleteModMetadata();
    void exportModMetadata();
    void changeModVersion();

   private:
    void setupFolderPanel();
    void setupFolderActions();
    void connectFolderSignals();
    void refreshFolders();
    void updateFolderTreeStates();
    void restoreTreeSelection();
    void syncScopeFromOrganization();
    void selectScope(const QString& scope, bool save = true);
    void applyScopeFilter();
    void updateScopeFolderIds();
    void updateScopeUi();
    bool isFolderScope() const;
    QString currentFolderId() const;
    bool resourceInCurrentScope(const Resource& resource);
    QList<Resource*> resourcesInScope();
    QList<Mod*> modsInFolderSubtree(const QString& folderId);
    int countModsInFolderSubtree(const QString& folderId);
    QSet<QString> currentResourceKeys();
    QString canonicalResourceKey(const Resource& resource) const;
    Resource* findResourceByInternalId(const QString& internalId);
    void processPendingAssignment();
    void startPendingAssignment(const QString& targetFolderId,
                                const QSet<QString>& knownKeys,
                                const QSet<QString>& dependencyFiles = {});
    QString ensureDependenciesFolder();
    void finishPendingAssignment();
    void clearPendingAssignment();
    void onFolderSelectionChanged(QTreeWidgetItem* current, QTreeWidgetItem* previous);
    void onFolderItemChanged(QTreeWidgetItem* item, int column);
    void showFolderContextMenu(const QPoint& pos);
    void toggleFolder(const QString& folderId, bool enable);
    void syncTreeSelection();
    QIcon folderIcon(bool open) const;

   protected:
    ModFolderModel* m_model;
    QPointer<ResourceDownload::ResourceDownloadDialog> m_downloadDialog;

   private:
    bool m_foldersEnabled = false;
    std::unique_ptr<ModFolderOrganization> m_organization;
    QWidget* m_folderPanel = nullptr;
    ModFolderTreeWidget* m_folderTree = nullptr;
    QToolButton* m_newFolderToolButton = nullptr;

    QAction* m_actionRenameFolder = nullptr;
    QAction* m_actionDeleteFolder = nullptr;
    QAction* m_folderActionsSeparator = nullptr;

    QString m_scope;
    QSet<QString> m_scopeFolderIds;
    QSet<QString> m_expandedFolderIds;
    bool m_treeInitialized = false;
    bool m_refreshingFolders = false;
    bool m_togglingFolder = false;

    // Tracks mods that appear while a download/update/dependency operation runs,
    // so they can be assigned to the folder that initiated the operation.
    struct PendingAssignment {
        QSet<QString> knownKeys;
        QSet<QString> dependencyFiles;
        QString targetFolderId;
        bool active = false;
    };
    PendingAssignment m_pendingAssignment;
    bool m_pendingFinalize = false;
    QSet<QString> m_downloadBeforeKeys;
    QString m_downloadTargetFolder;
};

class CoreModFolderPage : public ModFolderPage {
    Q_OBJECT
   public:
    explicit CoreModFolderPage(MinecraftInstance* inst, ModFolderModel* mods, QWidget* parent = 0);
    virtual ~CoreModFolderPage() = default;

    virtual QString displayName() const override { return tr("Core Mods"); }
    virtual QIcon icon() const override { return QIcon::fromTheme("coremods"); }
    virtual QString id() const override { return "coremods"; }
    virtual QString helpPage() const override { return "Core-mods"; }

    virtual bool shouldDisplay() const override;
};

class NilModFolderPage : public ModFolderPage {
    Q_OBJECT
   public:
    explicit NilModFolderPage(MinecraftInstance* inst, ModFolderModel* mods, QWidget* parent = 0);
    virtual ~NilModFolderPage() = default;

    virtual QString displayName() const override { return tr("Nilmods"); }
    virtual QIcon icon() const override { return QIcon::fromTheme("coremods"); }
    virtual QString id() const override { return "nilmods"; }
    virtual QString helpPage() const override { return "Nilmods"; }

    virtual bool shouldDisplay() const override;
};
