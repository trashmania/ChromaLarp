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

#include "ModFolderPage.h"
#include "minecraft/mod/Resource.h"
#include "ui/dialogs/ExportToModListDialog.h"
#include "ui/dialogs/InstallLoaderDialog.h"
#include "ui_ExternalResourcesPage.h"

#include <QAbstractItemModel>
#include <QAction>
#include <QDrag>
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QEvent>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QPalette>
#include <QPushButton>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSortFilterProxyModel>
#include <QSplitter>
#include <QStyle>
#include <QToolButton>
#include <QTranslator>
#include <QVBoxLayout>
#include <algorithm>
#include <memory>

#include "Application.h"
#include "FileSystem.h"
#include "Json.h"
#include "settings/Setting.h"

#include "ui/dialogs/CustomMessageBox.h"
#include "ui/dialogs/ResourceDownloadDialog.h"
#include "ui/dialogs/ResourceUpdateDialog.h"

#include "minecraft/PackProfile.h"
#include "minecraft/VersionFilterData.h"
#include "minecraft/mod/Mod.h"
#include "minecraft/mod/ModFolderModel.h"
#include "minecraft/mod/ModFolderOrganization.h"
#include "ResourceDownloadTask.h"

#include "tasks/ConcurrentTask.h"
#include "tasks/Task.h"
#include "ui/dialogs/ProgressDialog.h"

namespace {

ModFolderItemKind itemKind(const QTreeWidgetItem* item)
{
    if (!item) {
        return ModFolderItemKind::All;
    }
    return static_cast<ModFolderItemKind>(item->data(0, ModFolderItemRoles::Kind).toInt());
}

QString itemFolderId(const QTreeWidgetItem* item)
{
    if (!item) {
        return {};
    }
    return item->data(0, ModFolderItemRoles::FolderId).toString();
}

QString normalizedFileName(QString fileName)
{
    if (fileName.endsWith(".disabled")) {
        fileName.chop(9);
    }
    return fileName;
}

template <typename TaskPtrList>
QSet<QString> dependencyFileNames(const TaskPtrList& tasks)
{
    QSet<QString> result;
    for (const auto& task : tasks) {
        auto* resourceTask = dynamic_cast<ResourceDownloadTask*>(task.data());
        if (resourceTask != nullptr && resourceTask->isDependency()) {
            result.insert(normalizedFileName(resourceTask->getFilename()));
        }
    }
    return result;
}

QTreeWidgetItem* findScopeItem(QTreeWidgetItem* item, const QString& scope)
{
    if (!item) {
        return nullptr;
    }
    const auto kind = itemKind(item);
    if (kind == ModFolderItemKind::All && scope.isEmpty()) {
        return item;
    }
    if (kind == ModFolderItemKind::Pool && scope == ModFolderOrganization::POOL_SCOPE) {
        return item;
    }
    if (kind == ModFolderItemKind::Folder && itemFolderId(item) == scope) {
        return item;
    }
    for (int i = 0; i < item->childCount(); ++i) {
        if (auto* found = findScopeItem(item->child(i), scope)) {
            return found;
        }
    }
    return nullptr;
}

class ModFoldersTranslator : public QTranslator {
   public:
    bool isEmpty() const override { return false; }

    QString translate(const char* context, const char* sourceText, const char* disambiguation, int n) const override
    {
        Q_UNUSED(disambiguation);
        Q_UNUSED(n);
        if (!context || qstrcmp(context, "ModFolderPage") != 0 || APPLICATION_DYN == nullptr) {
            return {};
        }
        const auto language = APPLICATION_DYN->settings()->get("Language").toString();
        if (!language.startsWith(QLatin1String("ru"), Qt::CaseInsensitive)) {
            return {};
        }

        static const QHash<QString, QString> translations = {
            { QStringLiteral("FOLDERS"), QStringLiteral("ПАПКИ") },
            { QStringLiteral("New Folder"), QStringLiteral("Новая папка") },
            { QStringLiteral("New Subfolder"), QStringLiteral("Новая подпапка") },
            { QStringLiteral("All Mods"), QStringLiteral("Все моды") },
            { QStringLiteral("No Folder"), QStringLiteral("Без папки") },
            { QStringLiteral("Drag mods into folders, between folders, or back to No Folder. One mod belongs to one folder."),
              QStringLiteral("Перетаскивайте моды в папки, между папками и обратно в «Без папки». Один мод — одна папка.") },
            { QStringLiteral("Rename Folder"), QStringLiteral("Переименовать папку") },
            { QStringLiteral("Delete Folder"), QStringLiteral("Удалить папку") },
            { QStringLiteral("Delete Folder (%1)"), QStringLiteral("Удалить папку (%1)") },
            { QStringLiteral("Expand All"), QStringLiteral("Развернуть всё") },
            { QStringLiteral("Folder name:"), QStringLiteral("Имя папки:") },
            { QStringLiteral("The folder name cannot be empty."), QStringLiteral("Имя папки не может быть пустым.") },
            { QStringLiteral("A folder with this name already exists here."),
              QStringLiteral("Папка с таким именем уже существует на этом уровне.") },
            { QStringLiteral("Download to %1"), QStringLiteral("Скачать в %1") },
            { QStringLiteral("Download mods into the folder \"%1\""), QStringLiteral("Скачать моды в папку «%1»") },
            { QStringLiteral("Try to check or update all selected mods (all mods in \"%1\" if none are selected)"),
              QStringLiteral("Проверить или обновить выбранные моды (все моды в папке «%1», если ничего не выбрано)") },
            { QStringLiteral("Try to check or update all selected mods (all mods without a folder if none are selected)"),
              QStringLiteral("Проверить или обновить выбранные моды (все моды без папки, если ничего не выбрано)") },
            { QStringLiteral("There are no mods in folder \"%1\" to check! :)"),
              QStringLiteral("В папке «%1» нет модов для проверки! :)") },
            { QStringLiteral("There are no mods without a folder to check! :)"),
              QStringLiteral("Нет модов без папки для проверки! :)") },
            { QStringLiteral("All mods in folder \"%1\" are up-to-date! :)"),
              QStringLiteral("Все моды в папке «%1» обновлены! :)") },
            { QStringLiteral("All mods without a folder are up-to-date! :)"),
              QStringLiteral("Все моды без папки обновлены! :)") },
            { QStringLiteral("No folder: %1 installed, %2 enabled"), QStringLiteral("Без папки: установлено %1, включено %2") },
            { QStringLiteral("No folder: %1 installed and enabled"), QStringLiteral("Без папки: установлено и включено %1") },
            { QStringLiteral("Folder \"%1\": %2 installed and enabled"),
              QStringLiteral("Папка «%1»: установлено и включено %2") },
            { QStringLiteral("Folder \"%1\": %2 installed, %3 enabled"), QStringLiteral("Папка «%1»: установлено %2, включено %3") },
            { QStringLiteral("Confirm Folder Deletion"), QStringLiteral("Подтвердить удаление папки") },
            { QStringLiteral("You are about to delete the empty folder \"%1\".\n\nAre you sure?"),
              QStringLiteral("Вы собираетесь удалить пустую папку «%1».\n\nВы уверены?") },
            { QStringLiteral("You are about to delete the folder \"%1\" and all %n mod(s) in it (including subfolders).\nThe "
                             "mods will be removed from the instance.\n\nAre you sure?"),
              QStringLiteral("Вы собираетесь удалить папку «%1» и все моды в ней (%n, включая подпапки).\nМоды будут удалены из "
                             "сборки.\n\nВы уверены?") },
            { QStringLiteral("\nThe game is currently running, which may cause crashes."),
              QStringLiteral("\nИгра сейчас запущена — это может вызвать сбои.") },
            { QStringLiteral("The following mods will be removed:"), QStringLiteral("Будут удалены следующие моды:") },
            { QStringLiteral("Dependencies"), QStringLiteral("Зависимости") },
        };
        const auto it = translations.constFind(QString::fromUtf8(sourceText));
        return it == translations.constEnd() ? QString() : it.value();
    }
};

QString promptFolderName(QWidget* parent,
                         const ModFolderOrganization& organization,
                         const QString& title,
                         const QString& initial,
                         const QString& parentId,
                         const QString& ignoreId)
{
    QString value = initial;
    while (true) {
        bool ok = false;
        value = QInputDialog::getText(parent, title, ModFolderPage::tr("Folder name:"), QLineEdit::Normal, value, &ok).trimmed();
        if (!ok) {
            return {};
        }
        if (value.isEmpty()) {
            QMessageBox::warning(parent, title, ModFolderPage::tr("The folder name cannot be empty."));
            continue;
        }
        if (!organization.isNameAvailable(parentId, value, ignoreId)) {
            QMessageBox::warning(parent, title, ModFolderPage::tr("A folder with this name already exists here."));
            continue;
        }
        return value;
    }
}

}  // namespace

/* -------------------------------------------------------------------------- */
/*                           ModFolderTreeWidget                              */
/* -------------------------------------------------------------------------- */

ModFolderTreeWidget::ModFolderTreeWidget(ModFolderPage* page, QWidget* parent) : QTreeWidget(parent), m_page(page)
{
    setColumnCount(3);
    setHeaderHidden(true);
    setRootIsDecorated(true);
    setIndentation(14);
    setUniformRowHeights(true);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setDragEnabled(true);
    setAcceptDrops(true);
    setDropIndicatorShown(false);
    setDragDropMode(QAbstractItemView::DragDrop);
    setDefaultDropAction(Qt::MoveAction);
    setContextMenuPolicy(Qt::CustomContextMenu);

    header()->setStretchLastSection(false);
    setColumnWidth(0, 22);
    header()->setSectionResizeMode(0, QHeaderView::Fixed);
    header()->setSectionResizeMode(1, QHeaderView::Stretch);
    header()->setSectionResizeMode(2, QHeaderView::Fixed);
    setColumnWidth(2, 36);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
}

QString ModFolderTreeWidget::folderIdForItem(QTreeWidgetItem* item) const
{
    if (item && itemKind(item) == ModFolderItemKind::Folder) {
        return itemFolderId(item);
    }
    return {};
}

bool ModFolderTreeWidget::folderDropTarget(QTreeWidgetItem* item, QString* newParentId) const
{
    if (!item) {
        *newParentId = {};
        return true;
    }
    switch (itemKind(item)) {
        case ModFolderItemKind::All:
            *newParentId = {};
            return true;
        case ModFolderItemKind::Folder:
            *newParentId = itemFolderId(item);
            return true;
        case ModFolderItemKind::Pool:
            return false;
    }
    return false;
}

void ModFolderTreeWidget::setDropTarget(QTreeWidgetItem* item, DropPlacement placement)
{
    if (m_dropTarget == item && m_dropPlacement == placement) {
        return;
    }
    QSignalBlocker blocker(this);
    auto clear = [](QTreeWidgetItem* target) {
        if (!target) {
            return;
        }
        for (int column = 0; column < 3; ++column) {
            target->setBackground(column, QBrush());
        }
    };
    clear(m_dropTarget);
    m_dropTarget = item;
    m_dropPlacement = placement;
    if (m_dropTarget && m_dropPlacement == DropPlacement::On) {
        QColor highlight = palette().color(QPalette::Highlight);
        highlight.setAlpha(90);
        for (int column = 0; column < 3; ++column) {
            m_dropTarget->setBackground(column, highlight);
        }
    }
    viewport()->update();
}

ModFolderTreeWidget::DropPlacement ModFolderTreeWidget::dropPlacementFor(QTreeWidgetItem* item, const QPoint& pos) const
{
    if (!item || itemKind(item) != ModFolderItemKind::Folder) {
        return DropPlacement::On;
    }
    const QRect rect = visualItemRect(item);
    if (!rect.isValid()) {
        return DropPlacement::On;
    }
    const int edge = qBound(4, rect.height() / 4, 10);
    if (pos.y() < rect.top() + edge) {
        return DropPlacement::Above;
    }
    if (pos.y() > rect.bottom() - edge) {
        return DropPlacement::Below;
    }
    return DropPlacement::On;
}

void ModFolderTreeWidget::paintEvent(QPaintEvent* event)
{
    QTreeWidget::paintEvent(event);
    if (!m_dropTarget || m_dropPlacement == DropPlacement::On) {
        return;
    }
    const QRect rect = visualItemRect(m_dropTarget);
    if (!rect.isValid()) {
        return;
    }
    QPainter painter(viewport());
    QColor color = palette().color(QPalette::Highlight);
    painter.setPen(QPen(color, 2));
    const int y = m_dropPlacement == DropPlacement::Above ? rect.top() : rect.bottom();
    painter.drawLine(0, y, viewport()->width(), y);
    painter.setBrush(color);
    painter.setPen(Qt::NoPen);
    const int x = qMax(0, rect.left() - 2);
    if (m_dropPlacement == DropPlacement::Above) {
        painter.drawPolygon(QPolygon({ QPoint(x, y), QPoint(x + 7, y - 4), QPoint(x + 7, y + 4) }));
    } else {
        painter.drawPolygon(QPolygon({ QPoint(x, y), QPoint(x + 7, y - 4), QPoint(x + 7, y + 4) }));
    }
}

void ModFolderTreeWidget::startDrag(Qt::DropActions)
{
    auto* item = currentItem();
    if (!item) {
        return;
    }
    const auto kind = itemKind(item);
    if (kind == ModFolderItemKind::Folder) {
        const auto id = itemFolderId(item);
        if (id.isEmpty()) {
            return;
        }
        auto* mime = new QMimeData();
        mime->setData(ModFolderPageMime::FolderId, id.toUtf8());
        auto* drag = new QDrag(this);
        drag->setMimeData(mime);
        const auto icon = item->icon(1);
        if (!icon.isNull()) {
            drag->setPixmap(icon.pixmap(24, 24));
        }
        drag->exec(Qt::MoveAction);
    }
}

void ModFolderTreeWidget::dragEnterEvent(QDragEnterEvent* event)
{
    if (event->mimeData()->hasFormat(ModFolderPageMime::ModIds) || event->mimeData()->hasFormat(ModFolderPageMime::FolderId)) {
        event->acceptProposedAction();
    } else {
        event->ignore();
    }
}

void ModFolderTreeWidget::dragMoveEvent(QDragMoveEvent* event)
{
    const auto* mime = event->mimeData();
    auto* item = itemAt(event->position().toPoint());

    if (mime->hasFormat(ModFolderPageMime::ModIds)) {
        event->acceptProposedAction();
        setDropTarget(item);
        return;
    }

    if (mime->hasFormat(ModFolderPageMime::FolderId)) {
        const auto folderId = QString::fromUtf8(mime->data(ModFolderPageMime::FolderId)).trimmed();
        const auto placement = dropPlacementFor(item, event->position().toPoint());
        if (placement != DropPlacement::On) {
            const auto targetId = folderIdForItem(item);
            if (folderId.isEmpty() || targetId.isEmpty() || targetId == folderId ||
                !m_page->canReorderFolder(folderId, targetId)) {
                event->ignore();
                setDropTarget(nullptr);
                return;
            }
            event->acceptProposedAction();
            setDropTarget(item, placement);
            return;
        }
        QString newParentId;
        if (folderId.isEmpty() || !folderDropTarget(item, &newParentId) || !m_page->canMoveFolder(folderId, newParentId)) {
            event->ignore();
            setDropTarget(nullptr);
            return;
        }
        event->acceptProposedAction();
        setDropTarget(item);
        return;
    }

    event->ignore();
    setDropTarget(nullptr);
}

void ModFolderTreeWidget::dragLeaveEvent(QDragLeaveEvent* event)
{
    setDropTarget(nullptr);
    QTreeWidget::dragLeaveEvent(event);
}

void ModFolderTreeWidget::dropEvent(QDropEvent* event)
{
    const auto* mime = event->mimeData();
    auto* item = itemAt(event->position().toPoint());
    setDropTarget(nullptr);

    if (mime->hasFormat(ModFolderPageMime::ModIds)) {
        const auto ids = QString::fromUtf8(mime->data(ModFolderPageMime::ModIds)).split('\n', Qt::SkipEmptyParts);
        const auto targetFolderId = folderIdForItem(item);
        event->acceptProposedAction();
        m_page->handleModDrop(ids, targetFolderId);
        return;
    }

    if (mime->hasFormat(ModFolderPageMime::FolderId)) {
        const auto folderId = QString::fromUtf8(mime->data(ModFolderPageMime::FolderId)).trimmed();
        const auto placement = dropPlacementFor(item, event->position().toPoint());
        if (placement != DropPlacement::On) {
            const auto targetId = folderIdForItem(item);
            if (folderId.isEmpty() || targetId.isEmpty() || targetId == folderId) {
                event->ignore();
                return;
            }
            if (m_page->handleFolderReorder(folderId, targetId, placement == DropPlacement::Below)) {
                event->acceptProposedAction();
            } else {
                event->ignore();
            }
            return;
        }
        QString newParentId;
        if (folderId.isEmpty() || !folderDropTarget(item, &newParentId) || !m_page->canMoveFolder(folderId, newParentId)) {
            event->ignore();
            return;
        }
        if (m_page->handleFolderDrop(folderId, newParentId)) {
            event->acceptProposedAction();
        } else {
            event->ignore();
        }
        return;
    }

    event->ignore();
}

void ModFolderTreeWidget::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_F2) {
        m_page->renameCurrentFolder();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Delete) {
        m_page->deleteCurrentFolder();
        event->accept();
        return;
    }
    QTreeWidget::keyPressEvent(event);
}

/* -------------------------------------------------------------------------- */
/*                                ModFolderPage                               */
/* -------------------------------------------------------------------------- */

ModFolderPage::ModFolderPage(MinecraftInstance* inst, ModFolderModel* model, QWidget* parent)
    : ExternalResourcesPage(inst, model, parent), m_model(model)
{
    m_ui->actionDownloadItem->setText(tr("Download Mods"));
    m_ui->actionDownloadItem->setToolTip(tr("Download mods from online mod platforms"));
    m_ui->actionDownloadItem->setEnabled(true);
    m_ui->actionsToolbar->insertActionBefore(m_ui->actionAddItem, m_ui->actionDownloadItem);

    connect(m_ui->actionDownloadItem, &QAction::triggered, this, &ModFolderPage::downloadMods);

    m_ui->actionUpdateItem->setToolTip(tr("Try to check or update all selected mods (all mods if none are selected)"));
    connect(m_ui->actionUpdateItem, &QAction::triggered, this, [this] { updateMods(); });
    m_ui->actionsToolbar->insertActionBefore(m_ui->actionAddItem, m_ui->actionUpdateItem);

    auto* updateMenu = new QMenu(this);

    auto* update = updateMenu->addAction(tr("Check for Updates"));
    connect(update, &QAction::triggered, this, [this] { updateMods(); });

    auto* updateReleasesOnly = updateMenu->addAction(tr("Check for Updates (Release only)"));
    connect(updateReleasesOnly, &QAction::triggered, this, [this] { updateMods(false, { ModPlatform::IndexedVersionType::Release }); });

    auto* updateIncludeBetas = updateMenu->addAction(tr("Check for Updates (Release and Beta)"));
    connect(updateIncludeBetas, &QAction::triggered, this,
            [this] { updateMods(false, { ModPlatform::IndexedVersionType::Release, ModPlatform::IndexedVersionType::Beta }); });

    auto* updateIncludeAlphas = updateMenu->addAction(tr("Check for Updates (Release, Beta and Alpha)"));
    connect(updateIncludeAlphas, &QAction::triggered, this, [this] {
        updateMods(false, { ModPlatform::IndexedVersionType::Release, ModPlatform::IndexedVersionType::Beta,
                            ModPlatform::IndexedVersionType::Alpha });
    });

    updateMenu->addAction(m_ui->actionVerifyItemDependencies);
    connect(m_ui->actionVerifyItemDependencies, &QAction::triggered, this, [this] { updateMods(true); });

    auto depsDisabled = APPLICATION->settings()->getSetting("ModDependenciesDisabled");
    m_ui->actionVerifyItemDependencies->setVisible(!depsDisabled->get().toBool());
    connect(depsDisabled.get(), &Setting::SettingChanged, this,
            [this](const Setting&, const QVariant& value) { m_ui->actionVerifyItemDependencies->setVisible(!value.toBool()); });

    updateMenu->addAction(m_ui->actionResetItemMetadata);
    connect(m_ui->actionResetItemMetadata, &QAction::triggered, this, &ModFolderPage::deleteModMetadata);

    m_ui->actionUpdateItem->setMenu(updateMenu);

    m_ui->actionChangeVersion->setToolTip(tr("Change a mod's version."));
    connect(m_ui->actionChangeVersion, &QAction::triggered, this, &ModFolderPage::changeModVersion);
    m_ui->actionsToolbar->insertActionAfter(m_ui->actionUpdateItem, m_ui->actionChangeVersion);

    m_ui->actionViewHomepage->setToolTip(tr("View the homepages of all selected mods."));

    m_ui->actionExportMetadata->setToolTip(tr("Export mod's metadata to text."));
    connect(m_ui->actionExportMetadata, &QAction::triggered, this, &ModFolderPage::exportModMetadata);
    m_ui->actionsToolbar->insertActionAfter(m_ui->actionViewHomepage, m_ui->actionExportMetadata);

    m_ui->actionsToolbar->insertActionAfter(m_ui->actionViewFolder, m_ui->actionViewConfigs);
    m_ui->actionsToolbar->insertActionAfter(m_ui->actionChangeVersion, m_ui->actionLockUpdates);
    m_ui->actionsToolbar->insertActionAfter(m_ui->actionLockUpdates, m_ui->actionUnlockUpdates);

    // Virtual folders are a feature of the main "Mods" page only.
    m_foldersEnabled = m_model->id() == "mods";
    if (m_foldersEnabled) {
        static bool translatorInstalled = false;
        if (!translatorInstalled) {
            QCoreApplication::installTranslator(new ModFoldersTranslator());
            translatorInstalled = true;
        }
        m_organization = std::make_unique<ModFolderOrganization>(FS::PathCombine(m_instance->instanceRoot(), "mod-folders.json"));
        m_organization->load();
        m_organization->pruneInvalidAssignments();
        m_scope = m_organization->selectedScope();
        updateScopeFolderIds();

        setupFolderPanel();
        setupFolderActions();
        connectFolderSignals();

        auto* proxy = static_cast<ResourceFolderModel::ProxyModel*>(m_filterModel);
        proxy->setExtraFilter([this](const Resource& resource) { return resourceInCurrentScope(resource); });

        m_ui->treeView->setDragEnabled(true);
        m_ui->treeView->setDragDropMode(QAbstractItemView::DragDrop);
        m_ui->treeView->setDefaultDropAction(Qt::MoveAction);

        // Give the Name column enough room next to the folder panel by compacting
        // the (interactive, saved) columns if they were wider than needed.
        auto* header = m_ui->treeView->header();
        if (header->sectionSize(ModFolderModel::VersionColumn) > 62) {
            header->resizeSection(ModFolderModel::VersionColumn, 58);
        }
        if (header->sectionSize(ModFolderModel::DateColumn) > 94) {
            header->resizeSection(ModFolderModel::DateColumn, 90);
        }
        if (header->sectionSize(ModFolderModel::ProviderColumn) > 72) {
            header->resizeSection(ModFolderModel::ProviderColumn, 68);
        }

        refreshFolders();
        updateScopeUi();
        updateCounts();
        updateActions();
    }
}

void ModFolderPage::setupFolderPanel()
{
    m_folderPanel = new QWidget(this);
    m_folderPanel->setObjectName("modFoldersPanel");
    m_folderPanel->setMinimumWidth(110);
    m_folderPanel->setMaximumWidth(650);

    auto* layout = new QVBoxLayout(m_folderPanel);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(6);

    auto* headerLayout = new QHBoxLayout();
    headerLayout->setContentsMargins(2, 0, 0, 0);
    auto* title = new QLabel(tr("FOLDERS"), m_folderPanel);
    QFont titleFont = title->font();
    titleFont.setBold(true);
    title->setFont(titleFont);
    headerLayout->addWidget(title);
    headerLayout->addStretch();

    m_newFolderToolButton = new QToolButton(m_folderPanel);
    m_newFolderToolButton->setAutoRaise(true);
    m_newFolderToolButton->setToolTip(tr("New Folder"));
    auto addIcon = QIcon::fromTheme("list-add");
    if (!addIcon.isNull()) {
        m_newFolderToolButton->setIcon(addIcon);
    } else {
        m_newFolderToolButton->setText(QStringLiteral("+"));
    }
    m_newFolderToolButton->setFixedSize(24, 24);
    headerLayout->addWidget(m_newFolderToolButton);
    layout->addLayout(headerLayout);

    m_folderTree = new ModFolderTreeWidget(this, m_folderPanel);
    layout->addWidget(m_folderTree, 1);

    // Move the resource list widgets into a right-hand panel and put the folder
    // panel next to it in a QSplitter so the sidebar can be resized by dragging
    // the divider.
    auto* splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setObjectName("modFoldersSplitter");
    splitter->setChildrenCollapsible(false);
    splitter->setHandleWidth(6);
    // Invisible drag hitbox: no visible strip between the folder panel and list.
    splitter->setStyleSheet(QStringLiteral(
        "QSplitter::handle { background-color: transparent; }"
        "QSplitter::handle:hover { background-color: transparent; }"));

    auto* listPanel = new QWidget(splitter);
    listPanel->setObjectName("modListPanel");
    auto* listLayout = new QGridLayout(listPanel);
    listLayout->setContentsMargins(0, 0, 0, 0);
    listLayout->setHorizontalSpacing(0);
    listLayout->setVerticalSpacing(0);
    auto moveToListPanel = [this, listLayout](QWidget* widget, int row) {
        m_ui->gridLayout->removeWidget(widget);
        listLayout->addWidget(widget, row, 0);
    };
    moveToListPanel(m_ui->counts, 0);
    moveToListPanel(m_ui->treeView, 1);
    moveToListPanel(m_ui->frame, 2);
    moveToListPanel(m_ui->filterEdit, 3);
    listLayout->setColumnStretch(0, 1);
    listLayout->setRowStretch(1, 1);

    splitter->addWidget(m_folderPanel);
    splitter->addWidget(listPanel);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);

    m_ui->gridLayout->addWidget(splitter, 0, 0, 5, 3);
    m_ui->gridLayout->setRowStretch(0, 1);
    m_ui->gridLayout->setColumnStretch(0, 1);

    int folderPanelWidth = 196;
    if (APPLICATION_DYN) {
        const int savedWidth = APPLICATION->settings()->get("ModFoldersPanelWidth").toInt();
        if (savedWidth > 0) {
            folderPanelWidth = savedWidth;
        }
    }
    folderPanelWidth = qBound(110, folderPanelWidth, 650);
    splitter->setSizes({ folderPanelWidth, qMax(240, width() - folderPanelWidth) });

    connect(splitter, &QSplitter::splitterMoved, this, [splitter] {
        if (!APPLICATION_DYN) {
            return;
        }
        const auto sizes = splitter->sizes();
        if (sizes.size() >= 2) {
            APPLICATION->settings()->set("ModFoldersPanelWidth", qBound(110, sizes.at(0), 650));
        }
    });
}

void ModFolderPage::setupFolderActions()
{
    m_actionRenameFolder = new QAction(tr("Rename Folder"), this);
    connect(m_actionRenameFolder, &QAction::triggered, this, &ModFolderPage::renameCurrentFolder);

    m_actionDeleteFolder = new QAction(tr("Delete Folder"), this);
    connect(m_actionDeleteFolder, &QAction::triggered, this, &ModFolderPage::deleteCurrentFolder);

    m_ui->actionsToolbar->insertActionBefore(m_ui->actionViewFolder, m_actionRenameFolder);
    m_ui->actionsToolbar->insertActionBefore(m_ui->actionViewFolder, m_actionDeleteFolder);
    m_folderActionsSeparator = m_ui->actionsToolbar->insertSeparator(m_ui->actionViewFolder);

    m_actionRenameFolder->setVisible(false);
    m_actionDeleteFolder->setVisible(false);
    m_folderActionsSeparator->setVisible(false);
}

void ModFolderPage::connectFolderSignals()
{
    connect(m_folderTree, &QTreeWidget::currentItemChanged, this, &ModFolderPage::onFolderSelectionChanged);
    connect(m_folderTree, &QTreeWidget::itemChanged, this, &ModFolderPage::onFolderItemChanged);
    connect(m_folderTree, &QTreeWidget::itemExpanded, this, [this](QTreeWidgetItem* item) {
        if (!m_refreshingFolders && itemKind(item) == ModFolderItemKind::Folder) {
            m_expandedFolderIds.insert(itemFolderId(item));
        }
    });
    connect(m_folderTree, &QTreeWidget::itemCollapsed, this, [this](QTreeWidgetItem* item) {
        if (!m_refreshingFolders && itemKind(item) == ModFolderItemKind::Folder) {
            m_expandedFolderIds.remove(itemFolderId(item));
        }
    });
    connect(m_folderTree, &QWidget::customContextMenuRequested, this, &ModFolderPage::showFolderContextMenu);
    connect(m_newFolderToolButton, &QToolButton::clicked, this, [this] { createFolder(); });

    auto* renameShortcut = new QShortcut(QKeySequence(Qt::Key_F2), m_folderTree);
    renameShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(renameShortcut, &QShortcut::activated, this, &ModFolderPage::renameCurrentFolder);

    auto* deleteShortcut = new QShortcut(QKeySequence::Delete, m_folderTree);
    deleteShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(deleteShortcut, &QShortcut::activated, this, &ModFolderPage::deleteCurrentFolder);

    auto onModelChanged = [this] {
        if (m_togglingFolder) {
            return;
        }
        refreshFolders();
        updateScopeUi();
        updateCounts();
        updateActions();
    };
    connect(m_model, &QAbstractItemModel::rowsInserted, this, onModelChanged);
    connect(m_model, &QAbstractItemModel::rowsRemoved, this, onModelChanged);
    connect(m_model, &QAbstractItemModel::dataChanged, this, onModelChanged);
    connect(m_model, &QAbstractItemModel::modelReset, this, onModelChanged);
    connect(m_model, &ResourceFolderModel::updateFinished, this, [this, onModelChanged] {
        processPendingAssignment();
        onModelChanged();
    });
}

QIcon ModFolderPage::folderIcon(bool open) const
{
    QIcon icon = QIcon::fromTheme(open ? "folder-open" : "folder");
    if (icon.isNull()) {
        icon = QIcon::fromTheme("viewfolder");
    }
    if (icon.isNull()) {
        icon = style()->standardIcon(open ? QStyle::SP_DirOpenIcon : QStyle::SP_DirIcon);
    }
    return icon;
}

bool ModFolderPage::shouldDisplay() const
{
    return true;
}

void ModFolderPage::updateFrame(const QModelIndex& current)
{
    auto sourceCurrent = m_filterModel->mapToSource(current);
    int row = sourceCurrent.row();
    if (row < 0 || row >= m_model->size()) {
        m_ui->frame->clear();
        return;
    }
    Mod& mod = m_model->at(row);
    m_ui->frame->updateWithMod(mod);
}

void ModFolderPage::removeItems(const QItemSelection& selection)
{
    if (m_instance != nullptr && m_instance->isRunning()) {
        auto response = CustomMessageBox::selectable(this, tr("Confirm Delete"),
                                                     tr("If you remove mods while the game is running it may crash your game.\n"
                                                        "Are you sure you want to do this?"),
                                                     QMessageBox::Warning, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                            ->exec();

        if (response != QMessageBox::Yes) {
            return;
        }
    }

    auto indexes = selection.indexes();
    auto affected = m_model->getAffectedMods(indexes, EnableAction::DISABLE);
    if (!affected.isEmpty()) {
        auto* box = CustomMessageBox::selectable(this, tr("Confirm Disable"),
                                                 tr("The mods you are trying to delete are required by %1 mods.\n"
                                                    "Do you want to disable them?")
                                                     .arg(affected.length()),
                                                 QMessageBox::Warning, QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel,
                                                 QMessageBox::Cancel);
        QString details = tr("The following mods depend on the mod(s) you want to remove:");
        for (auto indx : affected) {
            const Mod& mod = m_model->at(indx.row());
            details += QString("\n- %1 (%2)").arg(mod.name(), mod.internalId());
        }
        box->setDetailedText(details);
        const auto response = box->exec();

        if (response == QMessageBox::Cancel) {
            return;
        }
        if (response == QMessageBox::Yes) {
            m_model->setResourceEnabled(affected, EnableAction::DISABLE);
        }
    }

    if (m_foldersEnabled) {
        for (auto* mod : m_model->selectedMods(indexes)) {
            m_organization->forgetResource(*mod);
        }
    }
    m_model->deleteResources(indexes);
}

void ModFolderPage::downloadMods()
{
    auto* profile = m_instance->getPackProfile();
    if (profile->getModLoaders().isEmpty() && handleNoModLoader()) {
        return;
    }

    if (m_foldersEnabled) {
        m_downloadBeforeKeys = currentResourceKeys();
        m_downloadTargetFolder = currentFolderId();
        clearPendingAssignment();
    }

    m_downloadDialog = ResourceDownload::ResourceDownloadDialog::createMod(this, m_model, m_instance);
    connect(this, &QObject::destroyed, m_downloadDialog, &QDialog::close);
    connect(m_downloadDialog, &QDialog::finished, this, &ModFolderPage::downloadDialogFinished);

    m_downloadDialog->open();
}

void ModFolderPage::downloadDialogFinished(int result)
{
    if (result != 0) {
        QList<ResourceDownload::ResourceDownloadDialog::DownloadTaskPtr> downloadTasks;
        if (m_downloadDialog) {
            downloadTasks = m_downloadDialog->getTasks();
        } else {
            qWarning() << "ResourceDownloadDialog vanished before we could collect tasks!";
        }

        if (m_foldersEnabled) {
            startPendingAssignment(m_downloadTargetFolder, m_downloadBeforeKeys, dependencyFileNames(downloadTasks));
        }

        ConcurrentTask tasks(tr("Download Mods"), APPLICATION->settings()->get("NumberOfConcurrentDownloads").toInt());
        connect(&tasks, &Task::failed, this,
                [this](const QString& reason) { CustomMessageBox::selectable(this, tr("Error"), reason, QMessageBox::Critical)->show(); });
        connect(&tasks, &Task::succeeded, this, [this, &tasks]() {
            QStringList warnings = tasks.warnings();
            if (warnings.count()) {
                CustomMessageBox::selectable(this, tr("Warnings"), warnings.join('\n'), QMessageBox::Warning)->show();
            }
        });

        for (const auto& task : downloadTasks) {
            tasks.addTask(task);
        }

        ProgressDialog loadDialog(this);
        loadDialog.showSkipButton();
        loadDialog.execWithTask(&tasks);

        if (m_foldersEnabled) {
            finishPendingAssignment();
        } else {
            m_model->update();
        }
    } else if (m_foldersEnabled) {
        clearPendingAssignment();
        m_downloadBeforeKeys.clear();
        m_downloadTargetFolder.clear();
    }
    if (m_downloadDialog) {
        m_downloadDialog->deleteLater();
    }
}

void ModFolderPage::updateMods(bool includeDeps, std::vector<ModPlatform::IndexedVersionType> releaseTypes)
{
    auto* profile = m_instance->getPackProfile();
    if (profile->getModLoaders().isEmpty() && handleNoModLoader()) {
        return;
    }
    if (APPLICATION->settings()->get("ModMetadataDisabled").toBool()) {
        QMessageBox::critical(this, tr("Error"), tr("Mod updates are unavailable when metadata is disabled!"));
        return;
    }

    if (m_instance != nullptr && m_instance->isRunning()) {
        auto response =
            CustomMessageBox::selectable(this, tr("Confirm Update"),
                                         tr("Updating mods while the game is running may cause mod duplication and game crashes.\n"
                                            "The old files may not be deleted as they are in use.\n"
                                            "Are you sure you want to do this?"),
                                         QMessageBox::Warning, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                ->exec();

        if (response != QMessageBox::Yes) {
            return;
        }
    }
    auto selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection()).indexes();

    auto modsList = m_model->selectedResources(selection);
    bool useAll = modsList.empty();
    if (useAll) {
        if (m_foldersEnabled) {
            modsList = resourcesInScope();
        } else {
            modsList = m_model->allResources();
        }
    }
    if (modsList.isEmpty()) {
        if (useAll && m_foldersEnabled && m_scope == ModFolderOrganization::POOL_SCOPE) {
            CustomMessageBox::selectable(this, tr("Update checker"), tr("There are no mods without a folder to check! :)"))->exec();
        } else if (useAll && m_foldersEnabled && isFolderScope()) {
            CustomMessageBox::selectable(this, tr("Update checker"),
                                         tr("There are no mods in folder \"%1\" to check! :)").arg(m_organization->folderName(m_scope)))
                ->exec();
        }
        return;
    }

    ResourceUpdateDialog updateDialog(this, m_instance, m_model, modsList, includeDeps, profile->getModLoaders(), std::move(releaseTypes));
    updateDialog.checkCandidates();

    if (updateDialog.aborted()) {
        return;
    }
    if (updateDialog.noUpdates()) {
        QString message{ tr("'%1' is up-to-date! :)").arg(modsList.front()->name()) };
        if (modsList.size() > 1) {
            if (useAll) {
                if (m_foldersEnabled && isFolderScope()) {
                    message = tr("All mods in folder \"%1\" are up-to-date! :)").arg(m_organization->folderName(m_scope));
                } else if (m_foldersEnabled && m_scope == ModFolderOrganization::POOL_SCOPE) {
                    message = tr("All mods without a folder are up-to-date! :)");
                } else {
                    message = tr("All mods are up-to-date! :)");
                }
            } else {
                message = tr("All selected mods are up-to-date! :)");
            }
        }
        CustomMessageBox::selectable(this, tr("Update checker"), message)->exec();
        return;
    }

    if (updateDialog.exec() != 0) {
        const auto updateTasks = updateDialog.getTasks();
        if (m_foldersEnabled) {
            startPendingAssignment(currentFolderId(), currentResourceKeys(), dependencyFileNames(updateTasks));
        }

        ConcurrentTask tasks("Download Mods", APPLICATION->settings()->get("NumberOfConcurrentDownloads").toInt());
        connect(&tasks, &Task::failed, this,
                [this](const QString& reason) { CustomMessageBox::selectable(this, tr("Error"), reason, QMessageBox::Critical)->show(); });
        connect(&tasks, &Task::succeeded, this, [this, &tasks]() {
            QStringList warnings = tasks.warnings();
            if (warnings.count()) {
                CustomMessageBox::selectable(this, tr("Warnings"), warnings.join('\n'), QMessageBox::Warning)->show();
            }
        });

        for (const auto& task : updateTasks) {
            tasks.addTask(task);
        }

        ProgressDialog loadDialog(this);
        loadDialog.showSkipButton();
        loadDialog.execWithTask(&tasks);

        if (m_foldersEnabled) {
            finishPendingAssignment();
        } else {
            m_model->update();
        }
    }
}

void ModFolderPage::deleteModMetadata()
{
    auto selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection()).indexes();
    auto selectionCount = m_model->selectedMods(selection).length();
    if (selectionCount == 0) {
        return;
    }
    if (selectionCount > 1) {
        auto response = CustomMessageBox::selectable(this, tr("Confirm Removal"),
                                                     tr("You are about to remove the metadata for %1 mods.\n"
                                                        "Are you sure?")
                                                         .arg(selectionCount),
                                                     QMessageBox::Warning, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                            ->exec();

        if (response != QMessageBox::Yes) {
            return;
        }
    }

    QList<QPair<Mod*, QString>> preservedFolders;
    if (m_foldersEnabled && m_organization) {
        for (auto* mod : m_model->selectedMods(selection)) {
            preservedFolders.append({ mod, m_organization->folderForResource(*mod) });
        }
    }

    m_model->deleteMetadata(selection);

    // Metadata-based keys disappear together with the metadata. Keep the mod in
    // its folder by re-assigning it under its filename key.
    if (m_foldersEnabled && m_organization) {
        for (const auto& [mod, folderId] : preservedFolders) {
            if (!folderId.isEmpty() && m_organization->hasFolder(folderId)) {
                m_organization->assignResource(*mod, folderId);
            }
        }
    }
}

void ModFolderPage::changeModVersion()
{
    if (m_instance != nullptr && m_instance->isRunning()) {
        auto response = CustomMessageBox::selectable(
                            this, tr("Confirm Change Version"),
                            tr("Changing version of mods while the game is running may cause mod duplication and game crashes.\n"
                               "The old files may not be deleted as they are in use.\n"
                               "Are you sure you want to do this?"),
                            QMessageBox::Warning, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                            ->exec();

        if (response != QMessageBox::Yes) {
            return;
        }
    }

    auto* profile = m_instance->getPackProfile();
    if (profile->getModLoaders().isEmpty() && handleNoModLoader()) {
        return;
    }
    if (APPLICATION->settings()->get("ModMetadataDisabled").toBool()) {
        QMessageBox::critical(this, tr("Error"), tr("Mod updates are unavailable when metadata is disabled!"));
        return;
    }
    auto selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection()).indexes();
    auto modsList = m_model->selectedMods(selection);
    if (modsList.length() != 1 || modsList[0]->metadata() == nullptr) {
        return;
    }

    if (m_foldersEnabled) {
        m_downloadBeforeKeys = currentResourceKeys();
        m_downloadTargetFolder = m_organization->folderForResource(*modsList[0]);
        clearPendingAssignment();
    }

    m_downloadDialog = ResourceDownload::ResourceDownloadDialog::createMod(this, m_model, m_instance, true);
    connect(this, &QObject::destroyed, m_downloadDialog, &QDialog::close);
    connect(m_downloadDialog, &QDialog::finished, this, &ModFolderPage::downloadDialogFinished);

    m_downloadDialog->setResourceMetadata((*modsList.begin())->metadata());
    m_downloadDialog->open();
}

void ModFolderPage::exportModMetadata()
{
    auto selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection()).indexes();
    auto selectedMods = m_model->selectedMods(selection);
    if (selectedMods.length() == 0) {
        if (m_foldersEnabled) {
            for (Resource* resource : resourcesInScope()) {
                selectedMods.append(static_cast<Mod*>(resource));
            }
        } else {
            selectedMods = m_model->allMods();
        }
    }

    std::ranges::sort(selectedMods, [](const Mod* a, const Mod* b) { return a->name() < b->name(); });
    ExportToModListDialog dlg(m_instance->name(), selectedMods, this);
    dlg.exec();
}

/* -------------------------------------------------------------------------- */
/*                         Folder management / helpers                        */
/* -------------------------------------------------------------------------- */

QString ModFolderPage::folderParentId(const QString& folderId) const
{
    if (!m_organization) {
        return {};
    }
    if (const auto* folder = m_organization->folder(folderId)) {
        return folder->parentId;
    }
    return {};
}

bool ModFolderPage::isFolderDescendantOf(const QString& folderId, const QString& ancestorId) const
{
    return m_organization && m_organization->isDescendant(folderId, ancestorId);
}

bool ModFolderPage::canMoveFolder(const QString& folderId, const QString& newParentId) const
{
    if (!m_foldersEnabled || !m_organization || !m_organization->hasFolder(folderId)) {
        return false;
    }
    if (!newParentId.isEmpty() && !m_organization->hasFolder(newParentId)) {
        return false;
    }
    const auto* folder = m_organization->folder(folderId);
    if (folder == nullptr || folder->parentId == newParentId) {
        return false;
    }
    if (newParentId == folderId || m_organization->isDescendant(newParentId, folderId)) {
        return false;
    }
    return true;
}

bool ModFolderPage::handleFolderDrop(const QString& folderId, const QString& newParentId)
{
    if (!canMoveFolder(folderId, newParentId)) {
        return false;
    }
    if (!m_organization->moveFolder(folderId, newParentId)) {
        return false;
    }
    QString current = newParentId;
    while (!current.isEmpty() && m_organization->hasFolder(current)) {
        m_expandedFolderIds.insert(current);
        current = m_organization->folder(current)->parentId;
    }
    refreshFolders();
    updateScopeFolderIds();
    applyScopeFilter();
    updateScopeUi();
    updateCounts();
    updateActions();
    return true;
}

bool ModFolderPage::canReorderFolder(const QString& folderId, const QString& targetFolderId) const
{
    if (!m_foldersEnabled || !m_organization || folderId.isEmpty() || targetFolderId.isEmpty() || folderId == targetFolderId) {
        return false;
    }
    if (!m_organization->hasFolder(folderId) || !m_organization->hasFolder(targetFolderId)) {
        return false;
    }
    const auto* target = m_organization->folder(targetFolderId);
    if (target == nullptr) {
        return false;
    }
    const QString newParentId = target->parentId;
    if (newParentId == folderId || m_organization->isDescendant(newParentId, folderId)) {
        return false;
    }
    return true;
}

bool ModFolderPage::handleFolderReorder(const QString& folderId, const QString& targetFolderId, bool below)
{
    if (!canReorderFolder(folderId, targetFolderId)) {
        return false;
    }
    if (!m_organization->moveFolderRelative(folderId, targetFolderId, below)) {
        return false;
    }
    const auto* target = m_organization->folder(targetFolderId);
    QString current = target ? target->parentId : QString();
    while (!current.isEmpty() && m_organization->hasFolder(current)) {
        m_expandedFolderIds.insert(current);
        current = m_organization->folder(current)->parentId;
    }
    refreshFolders();
    updateScopeFolderIds();
    applyScopeFilter();
    updateScopeUi();
    updateCounts();
    updateActions();
    return true;
}

void ModFolderPage::handleModDrop(const QStringList& resourceIds, const QString& targetFolderId)
{
    if (!m_foldersEnabled || !m_organization) {
        return;
    }
    bool changed = false;
    for (const auto& internalId : resourceIds) {
        Resource* resource = findResourceByInternalId(internalId);
        if (!resource) {
            continue;
        }
        m_organization->assignResource(*resource, targetFolderId);
        changed = true;
    }
    if (changed) {
        m_ui->treeView->clearSelection();
        m_ui->treeView->setCurrentIndex(QModelIndex());
        applyScopeFilter();
        refreshFolders();
        updateScopeUi();
        updateCounts();
        updateActions();
    }
}

Resource* ModFolderPage::findResourceByInternalId(const QString& internalId)
{
    if (internalId.isEmpty()) {
        return nullptr;
    }
    for (Resource* resource : m_model->allResources()) {
        if (resource->internalId() == internalId) {
            return resource;
        }
    }
    QString normalized = internalId;
    if (normalized.endsWith(".disabled")) {
        normalized.chop(9);
    }
    for (Resource* resource : m_model->allResources()) {
        if (ModFolderOrganization::normalizedFileName(*resource) == normalized) {
            return resource;
        }
    }
    return nullptr;
}

void ModFolderPage::createFolder(const QString& parentId)
{
    if (!m_foldersEnabled || !m_organization) {
        return;
    }
    auto actualParent = parentId;
    if (!actualParent.isEmpty() && !m_organization->hasFolder(actualParent)) {
        actualParent.clear();
    }
    const auto defaultName = m_organization->uniqueName(actualParent, tr("New Folder"));
    const auto name = promptFolderName(this, *m_organization, tr("New Folder"), defaultName, actualParent, {});
    if (name.isEmpty()) {
        return;
    }
    const auto id = m_organization->createFolder(name, actualParent);
    if (id.isEmpty()) {
        return;
    }
    m_expandedFolderIds.insert(id);
    QString current = actualParent;
    while (!current.isEmpty() && m_organization->hasFolder(current)) {
        m_expandedFolderIds.insert(current);
        current = m_organization->folder(current)->parentId;
    }
    refreshFolders();
    selectScope(id);
    m_folderTree->setFocus();
}

void ModFolderPage::renameFolder(const QString& folderId)
{
    if (!m_foldersEnabled || !m_organization) {
        return;
    }
    const auto* folder = m_organization->folder(folderId);
    if (folder == nullptr) {
        return;
    }
    const auto name = promptFolderName(this, *m_organization, tr("Rename Folder"), folder->name, folder->parentId, folderId);
    if (name.isEmpty()) {
        return;
    }
    if (!m_organization->renameFolder(folderId, name)) {
        return;
    }
    refreshFolders();
    updateScopeUi();
    updateCounts();
    updateActions();
}

void ModFolderPage::renameCurrentFolder()
{
    if (isFolderScope()) {
        renameFolder(m_scope);
    }
}

void ModFolderPage::deleteFolder(const QString& folderId)
{
    if (!m_foldersEnabled || !m_organization) {
        return;
    }
    const auto* folder = m_organization->folder(folderId);
    if (folder == nullptr) {
        return;
    }
    const auto folderName = folder->name;
    const auto subtree = m_organization->subtreeIds(folderId);
    const QSet<QString> subtreeSet(subtree.begin(), subtree.end());

    QModelIndexList indexes;
    QStringList modNames;
    for (int i = 0; i < m_model->size(); ++i) {
        Mod& mod = m_model->at(i);
        if (subtreeSet.contains(m_organization->folderForResource(mod))) {
            indexes.append(m_model->index(i, 0));
            modNames.append(mod.name());
        }
    }

    QString text;
    if (indexes.isEmpty()) {
        text = tr("You are about to delete the empty folder \"%1\".\n\nAre you sure?").arg(folderName);
    } else {
        text = tr("You are about to delete the folder \"%1\" and all %n mod(s) in it (including subfolders).\n"
                  "The mods will be removed from the instance.\n\n"
                  "Are you sure?",
                  "", static_cast<int>(indexes.size()))
                   .arg(folderName);
        if (m_instance != nullptr && m_instance->isRunning()) {
            text += tr("\nThe game is currently running, which may cause crashes.");
        }
    }

    auto* box = CustomMessageBox::selectable(this, tr("Confirm Folder Deletion"), text, QMessageBox::Warning,
                                             QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (!indexes.isEmpty()) {
        box->setDetailedText(tr("The following mods will be removed:") + "\n- " + modNames.join("\n- "));
    }
    if (box->exec() != QMessageBox::Yes) {
        return;
    }

    if (!indexes.isEmpty()) {
        auto affected = m_model->getAffectedMods(indexes, EnableAction::DISABLE);
        if (!affected.isEmpty()) {
            auto* depBox = CustomMessageBox::selectable(this, tr("Confirm Disable"),
                                                        tr("The mods you are trying to delete are required by %1 mods.\n"
                                                           "Do you want to disable them?")
                                                            .arg(affected.length()),
                                                        QMessageBox::Warning, QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel,
                                                        QMessageBox::Cancel);
            QString details = tr("The following mods depend on the mod(s) you want to remove:");
            for (auto indx : affected) {
                const Mod& mod = m_model->at(indx.row());
                details += QString("\n- %1 (%2)").arg(mod.name(), mod.internalId());
            }
            depBox->setDetailedText(details);
            const auto response = depBox->exec();
            if (response == QMessageBox::Cancel) {
                return;
            }
            if (response == QMessageBox::Yes) {
                m_model->setResourceEnabled(affected, EnableAction::DISABLE);
            }
        }
        m_model->deleteResources(indexes);
    }

    m_organization->deleteFolder(folderId);
    syncScopeFromOrganization();
    refreshFolders();
    updateScopeUi();
    updateCounts();
    updateActions();
}

void ModFolderPage::deleteCurrentFolder()
{
    if (isFolderScope()) {
        deleteFolder(m_scope);
    }
}

void ModFolderPage::showFolderContextMenu(const QPoint& pos)
{
    auto* item = m_folderTree->itemAt(pos);
    QMenu menu(this);

    if (item && itemKind(item) == ModFolderItemKind::Folder) {
        const auto folderId = itemFolderId(item);
        const auto name = m_organization->folderName(folderId);
        auto* newSubfolder = menu.addAction(tr("New Subfolder"));
        connect(newSubfolder, &QAction::triggered, this, [this, folderId] { createFolder(folderId); });
        auto* rename = menu.addAction(tr("Rename Folder"));
        connect(rename, &QAction::triggered, this, [this, folderId] { renameFolder(folderId); });
        auto* del = menu.addAction(tr("Delete Folder (%1)").arg(countModsInFolderSubtree(folderId)));
        connect(del, &QAction::triggered, this, [this, folderId] { deleteFolder(folderId); });
        menu.addSeparator();
        auto* newTop = menu.addAction(tr("New Folder"));
        connect(newTop, &QAction::triggered, this, [this] { createFolder(); });
        Q_UNUSED(name);
    } else {
        auto* newFolder = menu.addAction(tr("New Folder"));
        connect(newFolder, &QAction::triggered, this, [this] { createFolder(); });
        if (item && itemKind(item) == ModFolderItemKind::All) {
            auto* expandAll = menu.addAction(tr("Expand All"));
            connect(expandAll, &QAction::triggered, this, [this] {
                for (const auto& folder : m_organization->folders()) {
                    m_expandedFolderIds.insert(folder.id);
                }
                refreshFolders();
            });
        }
    }

    menu.exec(m_folderTree->viewport()->mapToGlobal(pos));
}

/* -------------------------------------------------------------------------- */
/*                             Scope and filtering                            */
/* -------------------------------------------------------------------------- */

bool ModFolderPage::isFolderScope() const
{
    return m_foldersEnabled && m_organization && !m_scope.isEmpty() && m_scope != ModFolderOrganization::POOL_SCOPE &&
           m_organization->hasFolder(m_scope);
}

QString ModFolderPage::currentFolderId() const
{
    return isFolderScope() ? m_scope : QString();
}

void ModFolderPage::updateScopeFolderIds()
{
    m_scopeFolderIds.clear();
    if (isFolderScope()) {
        const auto ids = m_organization->subtreeIds(m_scope);
        m_scopeFolderIds = QSet<QString>(ids.begin(), ids.end());
    }
}

bool ModFolderPage::resourceInCurrentScope(const Resource& resource)
{
    if (!m_foldersEnabled || !m_organization || m_scope.isEmpty()) {
        return true;
    }
    const auto folderId = m_organization->folderForResource(resource);
    if (m_scope == ModFolderOrganization::POOL_SCOPE) {
        return folderId.isEmpty();
    }
    return m_scopeFolderIds.contains(folderId);
}

QList<Resource*> ModFolderPage::resourcesInScope()
{
    if (!m_foldersEnabled || !m_organization || m_scope.isEmpty()) {
        return m_model->allResources();
    }
    QList<Resource*> result;
    for (Resource* resource : m_model->allResources()) {
        if (resourceInCurrentScope(*resource)) {
            result.append(resource);
        }
    }
    return result;
}

QList<Mod*> ModFolderPage::modsInFolderSubtree(const QString& folderId)
{
    QList<Mod*> result;
    if (!m_organization || !m_organization->hasFolder(folderId)) {
        return result;
    }
    const auto ids = m_organization->subtreeIds(folderId);
    const QSet<QString> set(ids.begin(), ids.end());
    for (int i = 0; i < m_model->size(); ++i) {
        Mod& mod = m_model->at(i);
        if (set.contains(m_organization->folderForResource(mod))) {
            result.append(&mod);
        }
    }
    return result;
}

int ModFolderPage::countModsInFolderSubtree(const QString& folderId)
{
    return static_cast<int>(modsInFolderSubtree(folderId).size());
}

QSet<QString> ModFolderPage::currentResourceKeys()
{
    QSet<QString> keys;
    for (Resource* resource : m_model->allResources()) {
        const auto key = canonicalResourceKey(*resource);
        if (!key.isEmpty()) {
            keys.insert(key);
        }
    }
    return keys;
}

QString ModFolderPage::canonicalResourceKey(const Resource& resource) const
{
    const auto metaKey = ModFolderOrganization::metadataKey(resource);
    return metaKey.isEmpty() ? ModFolderOrganization::fileKey(resource) : metaKey;
}

void ModFolderPage::applyScopeFilter()
{
    if (!m_foldersEnabled) {
        return;
    }
    if (auto* proxy = static_cast<ResourceFolderModel::ProxyModel*>(m_filterModel)) {
        proxy->refreshFilter();
    }
}

void ModFolderPage::selectScope(const QString& scope, bool save)
{
    if (!m_foldersEnabled || !m_organization) {
        return;
    }
    auto normalized = scope;
    if (normalized != ModFolderOrganization::POOL_SCOPE && !normalized.isEmpty() && !m_organization->hasFolder(normalized)) {
        normalized.clear();
    }
    m_scope = normalized;
    if (save) {
        m_organization->setSelectedScope(normalized);
    }
    updateScopeFolderIds();
    applyScopeFilter();

    m_ui->treeView->clearSelection();
    m_ui->treeView->setCurrentIndex(QModelIndex());
    syncTreeSelection();

    updateScopeUi();
    updateCounts();
    updateActions();
}

void ModFolderPage::syncScopeFromOrganization()
{
    if (!m_organization) {
        m_scope.clear();
    } else {
        m_scope = m_organization->selectedScope();
    }
    updateScopeFolderIds();
    applyScopeFilter();
    m_ui->treeView->clearSelection();
    m_ui->treeView->setCurrentIndex(QModelIndex());
}

void ModFolderPage::syncTreeSelection()
{
    if (!m_folderTree) {
        return;
    }
    QTreeWidgetItem* target = nullptr;
    for (int i = 0; i < m_folderTree->topLevelItemCount(); ++i) {
        if ((target = findScopeItem(m_folderTree->topLevelItem(i), m_scope))) {
            break;
        }
    }
    if (!target) {
        m_scope.clear();
        updateScopeFolderIds();
        if (m_folderTree->topLevelItemCount() > 0) {
            target = m_folderTree->topLevelItem(0);
        }
    }
    if (target && m_folderTree->currentItem() != target) {
        QSignalBlocker blocker(m_folderTree);
        m_folderTree->setCurrentItem(target);
    }
}

void ModFolderPage::onFolderSelectionChanged(QTreeWidgetItem* current, QTreeWidgetItem* /*previous*/)
{
    if (m_refreshingFolders || !current || !m_foldersEnabled) {
        return;
    }
    QString scope;
    switch (itemKind(current)) {
        case ModFolderItemKind::All:
            scope.clear();
            break;
        case ModFolderItemKind::Pool:
            scope = ModFolderOrganization::POOL_SCOPE;
            break;
        case ModFolderItemKind::Folder:
            scope = itemFolderId(current);
            break;
    }
    if (scope != m_scope) {
        selectScope(scope);
    }
}

void ModFolderPage::onFolderItemChanged(QTreeWidgetItem* item, int column)
{
    if (m_refreshingFolders || !item || column != 0 || !m_foldersEnabled) {
        return;
    }
    if (itemKind(item) != ModFolderItemKind::Folder) {
        return;
    }
    const auto folderId = itemFolderId(item);
    auto state = item->checkState(0);
    const auto previous = static_cast<Qt::CheckState>(item->data(0, ModFolderItemRoles::PreviousCheckState).toInt());
    if (state == previous) {
        // Not a checkbox change (e.g. a visual highlight update).
        return;
    }
    if (state == Qt::PartiallyChecked) {
        state = previous == Qt::Checked ? Qt::Unchecked : Qt::Checked;
    }
    if (state == Qt::PartiallyChecked) {
        updateFolderTreeStates();
        return;
    }
    // toggleFolder() updates the existing tree items in place (it must not
    // delete/rebuild the QTreeWidgetItem while QTreeWidget is still emitting
    // itemChanged for that same item, which used to crash for the selected folder).
    toggleFolder(folderId, state == Qt::Checked);
}

void ModFolderPage::toggleFolder(const QString& folderId, bool enable)
{
    if (!m_foldersEnabled || !m_organization || !m_organization->hasFolder(folderId) || m_togglingFolder) {
        return;
    }
    const auto subtree = m_organization->subtreeIds(folderId);
    const QSet<QString> subtreeSet(subtree.begin(), subtree.end());

    QModelIndexList indexes;
    for (int i = 0; i < m_model->size(); ++i) {
        Mod& mod = m_model->at(i);
        if (!subtreeSet.contains(m_organization->folderForResource(mod))) {
            continue;
        }
        if (mod.enabled() != enable) {
            indexes.append(m_model->index(i, 0));
        }
    }

    if (!indexes.isEmpty()) {
        m_togglingFolder = true;
        m_model->setResourceEnabled(indexes, enable ? EnableAction::ENABLE : EnableAction::DISABLE);
        m_togglingFolder = false;
    }
    // Do not rebuild/clear the folder tree here: we may still be inside
    // QTreeWidget::itemChanged for an item that `clear()` would delete.
    updateFolderTreeStates();
    updateScopeUi();
    updateCounts();
    updateActions();
}

/* -------------------------------------------------------------------------- */
/*                              Pending assignment                            */
/* -------------------------------------------------------------------------- */

void ModFolderPage::startPendingAssignment(const QString& targetFolderId,
                                          const QSet<QString>& knownKeys,
                                          const QSet<QString>& dependencyFiles)
{
    m_pendingAssignment.knownKeys = knownKeys;
    m_pendingAssignment.dependencyFiles = dependencyFiles;
    m_pendingAssignment.targetFolderId =
        (m_organization && m_organization->hasFolder(targetFolderId)) ? targetFolderId : QString();
    m_pendingAssignment.active = true;
    m_pendingFinalize = false;
}

QString ModFolderPage::ensureDependenciesFolder()
{
    if (!m_organization) {
        return {};
    }
    const QString desired = tr("Dependencies");
    const QStringList aliases = { desired, QStringLiteral("Dependencies"), QString::fromUtf8("Зависимости") };
    for (const auto& folder : m_organization->folders()) {
        if (!folder.parentId.isEmpty()) {
            continue;
        }
        for (const auto& alias : aliases) {
            if (folder.name.compare(alias, Qt::CaseInsensitive) == 0) {
                m_expandedFolderIds.insert(folder.id);
                return folder.id;
            }
        }
    }
    const auto id = m_organization->createFolder(m_organization->uniqueName({}, desired), {});
    if (!id.isEmpty()) {
        m_expandedFolderIds.insert(id);
    }
    return id;
}

void ModFolderPage::processPendingAssignment()
{
    if (!m_pendingAssignment.active || !m_organization) {
        return;
    }
    bool changed = false;
    for (Resource* resource : m_model->allResources()) {
        const auto key = canonicalResourceKey(*resource);
        if (key.isEmpty() || m_pendingAssignment.knownKeys.contains(key)) {
            continue;
        }
        m_pendingAssignment.knownKeys.insert(key);
        QString targetFolder = m_pendingAssignment.targetFolderId;
        if (m_pendingAssignment.dependencyFiles.contains(ModFolderOrganization::normalizedFileName(*resource))) {
            targetFolder = ensureDependenciesFolder();
        }
        m_organization->assignResource(*resource, targetFolder);
        changed = true;
    }
    if (m_pendingFinalize) {
        clearPendingAssignment();
    }
    if (changed) {
        applyScopeFilter();
        refreshFolders();
        updateScopeUi();
        updateCounts();
        updateActions();
    }
}

void ModFolderPage::finishPendingAssignment()
{
    if (!m_foldersEnabled) {
        m_model->update();
        return;
    }
    if (!m_pendingAssignment.active) {
        m_model->update();
        return;
    }
    m_pendingFinalize = true;
    m_model->update();
}

void ModFolderPage::clearPendingAssignment()
{
    m_pendingAssignment = {};
    m_pendingFinalize = false;
}

/* -------------------------------------------------------------------------- */
/*                              Tree reconstruction                           */
/* -------------------------------------------------------------------------- */

void ModFolderPage::updateFolderTreeStates()
{
    if (!m_foldersEnabled || !m_folderTree || !m_organization) {
        return;
    }

    struct FolderStats {
        int total = 0;
        int enabled = 0;
    };
    QHash<QString, FolderStats> stats;
    int poolCount = 0;
    for (Resource* resource : m_model->allResources()) {
        auto folderId = m_organization->folderForResource(*resource);
        if (folderId.isEmpty()) {
            poolCount++;
            continue;
        }
        QSet<QString> seen;
        while (!folderId.isEmpty() && !seen.contains(folderId)) {
            seen.insert(folderId);
            auto& stat = stats[folderId];
            stat.total++;
            if (resource->enabled()) {
                stat.enabled++;
            }
            const auto* folder = m_organization->folder(folderId);
            folderId = folder ? folder->parentId : QString();
        }
    }

    const auto disabledTextColor = m_folderTree->palette().color(QPalette::Disabled, QPalette::Text);
    m_refreshingFolders = true;
    QSignalBlocker blocker(m_folderTree);

    std::function<void(QTreeWidgetItem*)> updateItem = [&](QTreeWidgetItem* item) {
        if (!item) {
            return;
        }
        switch (itemKind(item)) {
            case ModFolderItemKind::All:
                item->setText(2, QString::number(m_model->size()));
                break;
            case ModFolderItemKind::Pool:
                item->setText(2, QString::number(poolCount));
                break;
            case ModFolderItemKind::Folder: {
                const auto id = itemFolderId(item);
                const auto stat = stats.value(id);
                Qt::CheckState checkState = Qt::Checked;
                if (stat.total > 0 && stat.enabled == 0) {
                    checkState = Qt::Unchecked;
                } else if (stat.total > 0 && stat.enabled < stat.total) {
                    checkState = Qt::PartiallyChecked;
                }
                item->setCheckState(0, checkState);
                item->setData(0, ModFolderItemRoles::PreviousCheckState, static_cast<int>(checkState));
                item->setText(2, QString::number(stat.total));
                if (stat.total > 0 && stat.enabled == 0) {
                    QFont font = item->font(1);
                    font.setStrikeOut(true);
                    item->setFont(1, font);
                    item->setForeground(1, disabledTextColor);
                } else {
                    item->setData(1, Qt::FontRole, QVariant());
                    item->setData(1, Qt::ForegroundRole, QVariant());
                }
                break;
            }
        }
        for (int i = 0; i < item->childCount(); ++i) {
            updateItem(item->child(i));
        }
    };
    for (int i = 0; i < m_folderTree->topLevelItemCount(); ++i) {
        updateItem(m_folderTree->topLevelItem(i));
    }
    m_refreshingFolders = false;
}

void ModFolderPage::refreshFolders()
{
    if (!m_foldersEnabled || !m_folderTree || !m_organization) {
        return;
    }

    struct FolderStats {
        int total = 0;
        int enabled = 0;
    };
    QHash<QString, FolderStats> stats;
    int poolCount = 0;
    for (Resource* resource : m_model->allResources()) {
        auto folderId = m_organization->folderForResource(*resource);
        if (folderId.isEmpty()) {
            poolCount++;
            continue;
        }
        // Count into the folder and all its ancestors.
        QSet<QString> seen;
        while (!folderId.isEmpty() && !seen.contains(folderId)) {
            seen.insert(folderId);
            auto& stat = stats[folderId];
            stat.total++;
            if (resource->enabled()) {
                stat.enabled++;
            }
            const auto* folder = m_organization->folder(folderId);
            folderId = folder ? folder->parentId : QString();
        }
    }

    m_refreshingFolders = true;
    QSignalBlocker blocker(m_folderTree);
    m_folderTree->clearDropTarget();
    m_folderTree->clear();

    const auto disabledTextColor = m_folderTree->palette().color(QPalette::Disabled, QPalette::Text);

    auto addItem = [&](QTreeWidgetItem* parent, ModFolderItemKind kind, const QString& id, const QString& name, int count, bool checked,
                       Qt::CheckState checkState, bool hasCheckbox) {
        QTreeWidgetItem* item = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(m_folderTree);
        item->setData(0, ModFolderItemRoles::Kind, static_cast<int>(kind));
        if (!id.isEmpty()) {
            item->setData(0, ModFolderItemRoles::FolderId, id);
        }
        Qt::ItemFlags flags = Qt::ItemIsSelectable | Qt::ItemIsEnabled;
        if (kind == ModFolderItemKind::Folder) {
            flags |= Qt::ItemIsUserCheckable | Qt::ItemIsDragEnabled;
        }
        item->setFlags(flags);
        if (hasCheckbox) {
            item->setCheckState(0, checkState);
            item->setData(0, ModFolderItemRoles::PreviousCheckState, static_cast<int>(checkState));
        }
        item->setText(1, name);
        const bool isOpen = kind == ModFolderItemKind::All || (kind == ModFolderItemKind::Folder);
        item->setIcon(1, folderIcon(isOpen));
        item->setText(2, QString::number(count));
        item->setTextAlignment(2, Qt::AlignRight | Qt::AlignVCenter);
        item->setForeground(2, disabledTextColor);
        Q_UNUSED(checked);
        return item;
    };

    auto* allItem = addItem(nullptr, ModFolderItemKind::All, {}, tr("All Mods"), static_cast<int>(m_model->size()), true, Qt::Checked, false);
    allItem->setIcon(1, folderIcon(true));

    addItem(nullptr, ModFolderItemKind::Pool, {}, tr("No Folder"), poolCount, true, Qt::Checked, false);

    std::function<QTreeWidgetItem*(const QString&, QTreeWidgetItem*)> addFolder = [&](const QString& id,
                                                                                     QTreeWidgetItem* parentItem) -> QTreeWidgetItem* {
        const auto* folder = m_organization->folder(id);
        if (!folder) {
            return nullptr;
        }
        const auto stat = stats.value(id);
        Qt::CheckState checkState = Qt::Checked;
        if (stat.total > 0 && stat.enabled == 0) {
            checkState = Qt::Unchecked;
        } else if (stat.total > 0 && stat.enabled < stat.total) {
            checkState = Qt::PartiallyChecked;
        }
        const bool expanded = !m_treeInitialized || m_expandedFolderIds.contains(id);
        auto* item = addItem(parentItem, ModFolderItemKind::Folder, id, folder->name, stat.total, stat.enabled == stat.total, checkState, true);
        item->setIcon(1, folderIcon(expanded));
        if (stat.total > 0 && stat.enabled == 0) {
            QFont font = item->font(1);
            font.setStrikeOut(true);
            item->setFont(1, font);
            item->setForeground(1, disabledTextColor);
        }
        for (const auto& childId : m_organization->childIds(id)) {
            addFolder(childId, item);
        }
        item->setExpanded(expanded);
        if (expanded) {
            m_expandedFolderIds.insert(id);
        }
        return item;
    };

    for (const auto& topId : m_organization->childIds({})) {
        addFolder(topId, nullptr);
    }

    if (!m_treeInitialized) {
        for (const auto& folder : m_organization->folders()) {
            m_expandedFolderIds.insert(folder.id);
        }
        m_treeInitialized = true;
    }

    m_refreshingFolders = false;

    // Make sure the current scope still exists after the rebuild.
    if (!m_scope.isEmpty() && m_scope != ModFolderOrganization::POOL_SCOPE && !m_organization->hasFolder(m_scope)) {
        m_scope.clear();
        m_organization->setSelectedScope(m_scope);
        updateScopeFolderIds();
        applyScopeFilter();
    }
    syncTreeSelection();
}

/* -------------------------------------------------------------------------- */
/*                             Actions, counts, UI                           */
/* -------------------------------------------------------------------------- */

void ModFolderPage::updateActions()
{
    ExternalResourcesPage::updateActions();
    if (!m_foldersEnabled || !m_organization) {
        return;
    }
    const bool hasSelection = m_ui->treeView->selectionModel()->hasSelection();
    if (!hasSelection && resourcesInScope().isEmpty()) {
        m_ui->actionUpdateItem->setEnabled(false);
    }
    updateScopeUi();
}

void ModFolderPage::updateScopeUi()
{
    if (!m_foldersEnabled || !m_organization) {
        return;
    }
    const bool folderScope = isFolderScope();
    const auto folderName = folderScope ? m_organization->folderName(m_scope) : QString();
    const int folderModCount = folderScope ? countModsInFolderSubtree(m_scope) : 0;

    if (folderScope) {
        m_ui->actionDownloadItem->setText(tr("Download to %1").arg(folderName));
        m_ui->actionDownloadItem->setToolTip(tr("Download mods into the folder \"%1\"").arg(folderName));
        m_ui->actionUpdateItem->setToolTip(
            tr("Try to check or update all selected mods (all mods in \"%1\" if none are selected)").arg(folderName));
    } else if (m_scope == ModFolderOrganization::POOL_SCOPE) {
        m_ui->actionDownloadItem->setText(tr("Download Mods"));
        m_ui->actionDownloadItem->setToolTip(tr("Download mods from online mod platforms"));
        m_ui->actionUpdateItem->setToolTip(
            tr("Try to check or update all selected mods (all mods without a folder if none are selected)"));
    } else {
        m_ui->actionDownloadItem->setText(tr("Download Mods"));
        m_ui->actionDownloadItem->setToolTip(tr("Download mods from online mod platforms"));
        m_ui->actionUpdateItem->setToolTip(tr("Try to check or update all selected mods (all mods if none are selected)"));
    }

    auto setActionVisible = [this](QAction* action, bool visible) {
        if (!action) {
            return;
        }
        m_ui->actionsToolbar->setActionVisible(action, visible);
    };

    setActionVisible(m_actionRenameFolder, folderScope);
    if (m_actionRenameFolder) {
        m_actionRenameFolder->setEnabled(folderScope);
    }
    setActionVisible(m_actionDeleteFolder, folderScope);
    if (m_actionDeleteFolder) {
        m_actionDeleteFolder->setEnabled(folderScope);
        m_actionDeleteFolder->setText(folderScope ? tr("Delete Folder (%1)").arg(folderModCount) : tr("Delete Folder"));
    }
    setActionVisible(m_folderActionsSeparator, folderScope);
}

void ModFolderPage::updateCounts()
{
    if (!m_foldersEnabled || !m_organization) {
        ExternalResourcesPage::updateCounts();
        return;
    }

    auto selection = m_filterModel->mapSelectionToSource(m_ui->treeView->selectionModel()->selection()).indexes();
    if (const auto selectedCount = std::count_if(selection.cbegin(), selection.cend(), [](auto v) { return v.column() == 0; });
        selectedCount > 1) {
        ExternalResourcesPage::updateCounts();
        return;
    }
    if (!m_filterModel->filterRegularExpression().pattern().isEmpty()) {
        ExternalResourcesPage::updateCounts();
        return;
    }

    const auto resources = resourcesInScope();
    const auto enabledCount = std::ranges::count_if(resources, [](Resource* res) { return res->enabled(); });

    QString text;
    if (m_scope.isEmpty()) {
        if (resources.count() == enabledCount) {
            text = tr("%1 installed and enabled").arg(resources.count());
        } else {
            text = tr("%1 installed, %2 enabled").arg(resources.count()).arg(enabledCount);
        }
    } else if (m_scope == ModFolderOrganization::POOL_SCOPE) {
        if (resources.count() == enabledCount) {
            text = tr("No folder: %1 installed and enabled").arg(resources.count());
        } else {
            text = tr("No folder: %1 installed, %2 enabled").arg(resources.count()).arg(enabledCount);
        }
    } else {
        const auto name = m_organization->folderName(m_scope);
        if (resources.count() == enabledCount) {
            text = tr("Folder \"%1\": %2 installed and enabled").arg(name).arg(resources.count());
        } else {
            text = tr("Folder \"%1\": %2 installed, %3 enabled").arg(name).arg(resources.count()).arg(enabledCount);
        }
    }
    m_ui->counts->setText(text);
}

/* -------------------------------------------------------------------------- */
/*                              Other mod pages                              */
/* -------------------------------------------------------------------------- */

CoreModFolderPage::CoreModFolderPage(MinecraftInstance* inst, ModFolderModel* mods, QWidget* parent) : ModFolderPage(inst, mods, parent)
{
    auto* version = inst->getPackProfile();
    if ((version != nullptr) && version->getComponent("net.minecraftforge") && version->getComponent("net.minecraft")) {
        auto minecraftCmp = version->getComponent("net.minecraft");
        if (!minecraftCmp->m_loaded) {
            if (auto res = version->reload(Net::Mode::Offline); !res) {
                qWarning() << "Failed to reload components:" << res.error();
            }
            auto update = version->getCurrentTask();
            if (update) {
                connect(update.get(), &Task::finished, this, [this] {
                    if (m_container) {
                        m_container->refreshContainer();
                    }
                });
                if (!update->isRunning()) {
                    update->start();
                }
            }
        }
    }
}

bool CoreModFolderPage::shouldDisplay() const
{
    if (ModFolderPage::shouldDisplay()) {
        auto* version = m_instance->getPackProfile();
        if ((version == nullptr) || !version->getComponent("net.minecraftforge") || !version->getComponent("net.minecraft")) {
            return false;
        }
        auto minecraftCmp = version->getComponent("net.minecraft");
        return minecraftCmp->m_loaded && minecraftCmp->getReleaseDateTime() < g_VersionFilterData.legacyCutoffDate;
    }
    return false;
}

NilModFolderPage::NilModFolderPage(MinecraftInstance* inst, ModFolderModel* mods, QWidget* parent) : ModFolderPage(inst, mods, parent) {}

bool NilModFolderPage::shouldDisplay() const
{
    return m_model->dir().exists();
}

// Helper function so this doesn't need to be duplicated 3 times
inline bool ModFolderPage::handleNoModLoader()
{
    int resp = QMessageBox::question(
        this, ModFolderPage::tr("Missing Mod Loader"),
        ModFolderPage::tr("You need to install a compatible mod loader before installing mods. Would you like to do so?"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
    if (resp == QMessageBox::Yes) {
        // Should be safe
        auto* profile = this->m_instance->getPackProfile();
        InstallLoaderDialog dialog(profile, QString(), this);
        // true if the user went through the install loader dialog
        // false if the dialog got canceled/closed
        bool dialogAccepted = dialog.exec() != 0;
        this->m_container->refreshContainer();

        if (!dialogAccepted) {
            return true;
        }
        if (profile->getModLoaders().isEmpty()) {
            CustomMessageBox::selectable(this, tr("Error"), tr("No mod loader was installed. Please try again."), QMessageBox::Warning)
                ->show();
            return true;
        }
        return false;
    }
    // Nothing happens the dialog is already closing
    // returning true so the caller doesn't go and continue with opening it's dialog without a mod loader
    return true;
}
