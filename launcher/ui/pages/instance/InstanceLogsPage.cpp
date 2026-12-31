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

#include "InstanceLogsPage.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QTreeWidget>
#include <QTranslator>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>

#include "Application.h"
#include "BaseInstance.h"
#include "DesktopServices.h"
#include "FileSystem.h"
#include "StringUtils.h"
#include "ui/GuiUtil.h"

namespace {

class InstanceLogsTranslator : public QTranslator {
   public:
    bool isEmpty() const override { return false; }

    QString translate(const char* context, const char* sourceText, const char* disambiguation, int n) const override
    {
        Q_UNUSED(disambiguation);
        Q_UNUSED(n);
        if (!context || qstrcmp(context, "InstanceLogsPage") != 0 || APPLICATION_DYN == nullptr) {
            return {};
        }
        const auto language = APPLICATION_DYN->settings()->get("Language").toString();
        if (!language.startsWith(QLatin1String("ru"), Qt::CaseInsensitive)) {
            return {};
        }

        static const QHash<QString, QString> translations = {
            { QStringLiteral("Logs"), QStringLiteral("Логи") },
            { QStringLiteral("Filter:"), QStringLiteral("Фильтр:") },
            { QStringLiteral("All logs"), QStringLiteral("Все логи") },
            { QStringLiteral("Client logs"), QStringLiteral("Клиентские") },
            { QStringLiteral("Server logs"), QStringLiteral("Серверные") },
            { QStringLiteral("Recent logs"), QStringLiteral("Последние логи") },
            { QStringLiteral("Open Folder"), QStringLiteral("Открыть папку") },
            { QStringLiteral("Delete Selected"), QStringLiteral("Удалить выбранные") },
            { QStringLiteral("Clear Logs"), QStringLiteral("Очистить логи") },
            { QStringLiteral("Name"), QStringLiteral("Имя") },
            { QStringLiteral("Type"), QStringLiteral("Тип") },
            { QStringLiteral("Size"), QStringLiteral("Размер") },
            { QStringLiteral("Modified"), QStringLiteral("Изменён") },
            { QStringLiteral("Client"), QStringLiteral("Клиент") },
            { QStringLiteral("Server"), QStringLiteral("Сервер") },
            { QStringLiteral("Logs: %1"), QStringLiteral("Логов: %1") },
            { QStringLiteral("Confirm Deletion"), QStringLiteral("Подтвердить удаление") },
            { QStringLiteral("Delete selected logs (%1)?"), QStringLiteral("Удалить выбранные логи (%1)?") },
            { QStringLiteral("Clear all logs (%1)?"), QStringLiteral("Очистить все логи (%1)?") },
            { QStringLiteral("The logs will be sent to your %1 if possible - otherwise they will be permanently deleted."),
              QStringLiteral("Логи будут перемещены в «%1», если возможно, иначе удалены навсегда.") },
            { QStringLiteral("The game is currently running. Deleting logs may cause issues."),
              QStringLiteral("Игра сейчас запущена. Удаление логов может вызвать проблемы.") },
            { QStringLiteral("Failed to delete some logs:"), QStringLiteral("Не удалось удалить некоторые логи:") },
            { QStringLiteral("Double-click a log to open it"), QStringLiteral("Дважды кликните по логу, чтобы открыть его") },
            { QStringLiteral("Recent logs (last 20)"), QStringLiteral("Последние логи (20 шт.)") },
            { QStringLiteral("Open the logs folder in the system file manager."),
              QStringLiteral("Открыть папку с логами в файловом менеджере.") },
            { QStringLiteral("Delete the selected logs"), QStringLiteral("Удалить выбранные логи") },
            { QStringLiteral("Delete all logs"), QStringLiteral("Удалить все логи") },
            { QStringLiteral("Error"), QStringLiteral("Ошибка") },
        };
        const auto it = translations.constFind(QString::fromUtf8(sourceText));
        return it == translations.constEnd() ? QString() : it.value();
    }
};

}  // namespace

InstanceLogsPage::InstanceLogsPage(BaseInstance* instance, QWidget* parent) : QWidget(parent), m_instance(instance)
{
    static bool translatorInstalled = false;
    if (!translatorInstalled) {
        QCoreApplication::installTranslator(new InstanceLogsTranslator());
        translatorInstalled = true;
    }

    m_logsRoot = logsRoot();

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 6, 0);
    layout->setSpacing(6);

    auto* topLayout = new QHBoxLayout();
    auto* filterLabel = new QLabel(tr("Filter:"), this);
    topLayout->addWidget(filterLabel);

    m_filterCombo = new QComboBox(this);
    m_filterCombo->addItem(tr("All logs"), static_cast<int>(FilterKind::All));
    m_filterCombo->addItem(tr("Client logs"), static_cast<int>(FilterKind::Client));
    m_filterCombo->addItem(tr("Server logs"), static_cast<int>(FilterKind::Server));
    m_filterCombo->addItem(tr("Recent logs"), static_cast<int>(FilterKind::Recent));
    m_filterCombo->setItemData(3, tr("Recent logs (last 20)"), Qt::ToolTipRole);
    m_filterCombo->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    topLayout->addWidget(m_filterCombo);
    topLayout->addStretch();

    m_openFolderButton = new QPushButton(tr("Open Folder"), this);
    m_openFolderButton->setToolTip(tr("Open the logs folder in the system file manager."));
    topLayout->addWidget(m_openFolderButton);
    layout->addLayout(topLayout);

    m_list = new QTreeWidget(this);
    m_list->setColumnCount(4);
    m_list->setHeaderLabels({ tr("Name"), tr("Type"), tr("Size"), tr("Modified") });
    m_list->setRootIsDecorated(false);
    m_list->setAlternatingRowColors(true);
    m_list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_list->setUniformRowHeights(true);
    m_list->setSortingEnabled(false);
    m_list->setContextMenuPolicy(Qt::ActionsContextMenu);
    m_list->setToolTip(tr("Double-click a log to open it"));
    auto* header = m_list->header();
    header->setStretchLastSection(false);
    header->setSectionResizeMode(0, QHeaderView::Stretch);
    header->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    header->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    header->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    layout->addWidget(m_list, 1);

    auto* bottomLayout = new QHBoxLayout();
    m_countLabel = new QLabel(this);
    bottomLayout->addWidget(m_countLabel);
    bottomLayout->addStretch();

    m_deleteSelectedButton = new QPushButton(tr("Delete Selected"), this);
    m_deleteSelectedButton->setToolTip(tr("Delete the selected logs"));
    bottomLayout->addWidget(m_deleteSelectedButton);

    m_clearLogsButton = new QPushButton(tr("Clear Logs"), this);
    m_clearLogsButton->setToolTip(tr("Delete all logs"));
    bottomLayout->addWidget(m_clearLogsButton);
    layout->addLayout(bottomLayout);

    connect(m_filterCombo, &QComboBox::currentIndexChanged, this, [this] { applyFilter(); });
    connect(m_openFolderButton, &QPushButton::clicked, this, &InstanceLogsPage::openLogsFolder);
    connect(m_deleteSelectedButton, &QPushButton::clicked, this, &InstanceLogsPage::deleteSelected);
    connect(m_clearLogsButton, &QPushButton::clicked, this, &InstanceLogsPage::clearLogs);
    connect(m_list, &QTreeWidget::itemSelectionChanged, this, &InstanceLogsPage::updateButtons);
    connect(m_list, &QTreeWidget::itemDoubleClicked, this, &InstanceLogsPage::openSelectedLog);

    m_watcher = new QFileSystemWatcher(this);
    connect(m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { refresh(); });

    refresh();
}

InstanceLogsPage::~InstanceLogsPage() = default;

QString InstanceLogsPage::logsRoot() const
{
    if (!m_instance) {
        return {};
    }
    return FS::PathCombine(m_instance->gameRoot(), "logs");
}

bool InstanceLogsPage::isServerLog(const QString& relativePath, const QString& fileName) const
{
    Q_UNUSED(fileName);
    const auto parts = relativePath.toLower().split('/', Qt::SkipEmptyParts);
    for (const auto& part : parts) {
        if (part.contains("server")) {
            return true;
        }
    }
    return false;
}

void InstanceLogsPage::rebuildEntries()
{
    m_entries.clear();
    if (m_logsRoot.isEmpty() || !QDir(m_logsRoot).exists()) {
        return;
    }

    QDir root(m_logsRoot);
    QDirIterator it(m_logsRoot, { "*.log", "*.log.gz" }, QDir::Files | QDir::Readable, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        const QFileInfo info = it.fileInfo();
        const auto relative = root.relativeFilePath(info.absoluteFilePath());
        LogEntry entry;
        entry.relativePath = relative;
        entry.absolutePath = info.absoluteFilePath();
        entry.fileName = info.fileName();
        entry.server = isServerLog(relative, entry.fileName);
        entry.size = info.size();
        entry.modified = info.lastModified();
        m_entries.append(std::move(entry));
    }

    auto latestPriority = [](const LogEntry& entry) {
        // The main logs/latest.log is always first, even if another nested latest.log is newer.
        if (entry.relativePath.compare(QLatin1String("latest.log"), Qt::CaseInsensitive) == 0) {
            return 0;
        }
        if (entry.fileName.compare(QLatin1String("latest.log"), Qt::CaseInsensitive) == 0) {
            return 1;
        }
        return 2;
    };
    std::sort(m_entries.begin(), m_entries.end(), [&latestPriority](const LogEntry& a, const LogEntry& b) {
        const int aPriority = latestPriority(a);
        const int bPriority = latestPriority(b);
        if (aPriority != bPriority) {
            return aPriority < bPriority;
        }
        if (a.modified != b.modified) {
            return a.modified > b.modified;
        }
        return a.relativePath.compare(b.relativePath, Qt::CaseInsensitive) < 0;
    });
}

void InstanceLogsPage::refresh()
{
    rebuildEntries();
    applyFilter();
}

void InstanceLogsPage::applyFilter()
{
    if (!m_list || !m_filterCombo) {
        return;
    }
    const auto selectedPaths = selectedRelativePaths();
    const auto kind = static_cast<FilterKind>(m_filterCombo->currentData().toInt());

    QList<LogEntry> visible;
    switch (kind) {
        case FilterKind::All:
            visible = m_entries;
            break;
        case FilterKind::Client:
            for (const auto& entry : m_entries) {
                if (!entry.server) {
                    visible.append(entry);
                }
            }
            break;
        case FilterKind::Server:
            for (const auto& entry : m_entries) {
                if (entry.server) {
                    visible.append(entry);
                }
            }
            break;
        case FilterKind::Recent:
            visible = m_entries.mid(0, std::min<qsizetype>(20, m_entries.size()));
            break;
    }

    m_list->clear();
    const QIcon icon = QIcon::fromTheme("log");
    for (const auto& entry : visible) {
        auto* item = new QTreeWidgetItem(m_list);
        item->setText(0, entry.relativePath);
        item->setText(1, entry.server ? tr("Server") : tr("Client"));
        item->setText(2, StringUtils::humanReadableFileSize(entry.size));
        item->setText(3, QLocale().toString(entry.modified, QLocale::ShortFormat));
        item->setToolTip(0, entry.absolutePath);
        item->setData(0, Qt::UserRole, entry.absolutePath);
        item->setData(0, Qt::UserRole + 1, entry.relativePath);
        if (!icon.isNull()) {
            item->setIcon(0, icon);
        }
        if (selectedPaths.contains(entry.relativePath)) {
            item->setSelected(true);
        }
    }

    m_countLabel->setText(tr("Logs: %1").arg(visible.size()));
    updateButtons();
}

QStringList InstanceLogsPage::selectedRelativePaths() const
{
    QStringList result;
    if (!m_list) {
        return result;
    }
    for (auto* item : m_list->selectedItems()) {
        result.append(item->data(0, Qt::UserRole + 1).toString());
    }
    return result;
}

void InstanceLogsPage::updateButtons()
{
    const bool hasSelection = m_list && !m_list->selectedItems().isEmpty();
    const bool hasLogs = !m_entries.isEmpty();
    if (m_deleteSelectedButton) {
        m_deleteSelectedButton->setEnabled(hasSelection);
    }
    if (m_clearLogsButton) {
        m_clearLogsButton->setEnabled(hasLogs);
    }
}

void InstanceLogsPage::deleteSelected()
{
    if (!m_list) {
        return;
    }
    const auto selected = m_list->selectedItems();
    if (selected.isEmpty()) {
        return;
    }

    QStringList names;
    QStringList absolutePaths;
    for (auto* item : selected) {
        names.append(item->data(0, Qt::UserRole + 1).toString());
        absolutePaths.append(item->data(0, Qt::UserRole).toString());
    }

    QString text = tr("Delete selected logs (%1)?").arg(names.size());
    text += QStringLiteral("\n\n") + tr("The logs will be sent to your %1 if possible - otherwise they will be permanently deleted.")
                                          .arg(GuiUtil::trashName());
    if (m_instance && m_instance->isRunning()) {
        text += QStringLiteral("\n\n") + tr("The game is currently running. Deleting logs may cause issues.");
    }

    QMessageBox box(QMessageBox::Question, tr("Confirm Deletion"), text, QMessageBox::Yes | QMessageBox::No, this);
    box.setDefaultButton(QMessageBox::No);
    if (names.size() > 5) {
        box.setDetailedText(names.join('\n'));
    }
    if (box.exec() != QMessageBox::Yes) {
        return;
    }

    QStringList failed;
    for (const auto& path : absolutePaths) {
        QFile file(path);
        if (!QFileInfo::exists(path)) {
            continue;
        }
        if (FS::trash(file.fileName())) {
            continue;
        }
        if (!file.remove()) {
            failed.append(path);
        }
    }
    if (!failed.isEmpty()) {
        QMessageBox::critical(this, tr("Error"), tr("Failed to delete some logs:") + "\n" + failed.join('\n'));
    }
    refresh();
}

void InstanceLogsPage::clearLogs()
{
    rebuildEntries();
    if (m_entries.isEmpty()) {
        return;
    }

    QStringList names;
    QStringList absolutePaths;
    for (const auto& entry : m_entries) {
        names.append(entry.relativePath);
        absolutePaths.append(entry.absolutePath);
    }

    QString text = tr("Clear all logs (%1)?").arg(names.size());
    text += QStringLiteral("\n\n") + tr("The logs will be sent to your %1 if possible - otherwise they will be permanently deleted.")
                                          .arg(GuiUtil::trashName());
    if (m_instance && m_instance->isRunning()) {
        text += QStringLiteral("\n\n") + tr("The game is currently running. Deleting logs may cause issues.");
    }

    QMessageBox box(QMessageBox::Question, tr("Confirm Deletion"), text, QMessageBox::Yes | QMessageBox::No, this);
    box.setDefaultButton(QMessageBox::No);
    if (names.size() > 5) {
        box.setDetailedText(names.join('\n'));
    }
    if (box.exec() != QMessageBox::Yes) {
        return;
    }

    QStringList failed;
    for (const auto& path : absolutePaths) {
        QFile file(path);
        if (!QFileInfo::exists(path)) {
            continue;
        }
        if (FS::trash(file.fileName())) {
            continue;
        }
        if (!file.remove()) {
            failed.append(path);
        }
    }
    if (!failed.isEmpty()) {
        QMessageBox::critical(this, tr("Error"), tr("Failed to delete some logs:") + "\n" + failed.join('\n'));
    }
    refresh();
}

void InstanceLogsPage::openLogsFolder()
{
    if (m_logsRoot.isEmpty()) {
        return;
    }
    QDir().mkpath(m_logsRoot);
    DesktopServices::openPath(m_logsRoot, true);
}

void InstanceLogsPage::openSelectedLog(QTreeWidgetItem* item, int column)
{
    Q_UNUSED(column);
    if (!item) {
        return;
    }
    const auto path = item->data(0, Qt::UserRole).toString();
    if (!path.isEmpty() && QFileInfo::exists(path)) {
        DesktopServices::openUrl(QUrl::fromLocalFile(path));
    }
}

void InstanceLogsPage::openedImpl()
{
    if (!m_logsRoot.isEmpty()) {
        QDir().mkpath(m_logsRoot);
        if (!m_watching) {
            m_watcher->addPath(m_logsRoot);
            m_watching = true;
        }
    }
    refresh();
}

void InstanceLogsPage::closedImpl()
{
    if (m_watching && m_watcher) {
        m_watcher->removePath(m_logsRoot);
        m_watching = false;
    }
}

void InstanceLogsPage::retranslate()
{
    if (!m_list || !m_filterCombo) {
        return;
    }
    m_list->setHeaderLabels({ tr("Name"), tr("Type"), tr("Size"), tr("Modified") });
    m_list->setToolTip(tr("Double-click a log to open it"));
    m_filterCombo->setItemText(0, tr("All logs"));
    m_filterCombo->setItemText(1, tr("Client logs"));
    m_filterCombo->setItemText(2, tr("Server logs"));
    m_filterCombo->setItemText(3, tr("Recent logs"));
    m_filterCombo->setItemData(3, tr("Recent logs (last 20)"), Qt::ToolTipRole);
    m_openFolderButton->setText(tr("Open Folder"));
    m_openFolderButton->setToolTip(tr("Open the logs folder in the system file manager."));
    m_deleteSelectedButton->setText(tr("Delete Selected"));
    m_deleteSelectedButton->setToolTip(tr("Delete the selected logs"));
    m_clearLogsButton->setText(tr("Clear Logs"));
    m_clearLogsButton->setToolTip(tr("Delete all logs"));
    applyFilter();
}
