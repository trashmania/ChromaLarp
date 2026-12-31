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

#include <QDateTime>
#include <QList>
#include <QWidget>

#include "ui/pages/BasePage.h"

class BaseInstance;
class QComboBox;
class QFileSystemWatcher;
class QLabel;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

class InstanceLogsPage : public QWidget, public BasePage {
    Q_OBJECT

   public:
    explicit InstanceLogsPage(BaseInstance* instance, QWidget* parent = nullptr);
    ~InstanceLogsPage() override;

    QString displayName() const override { return tr("Logs"); }
    QIcon icon() const override { return QIcon::fromTheme("log"); }
    QString id() const override { return "instance-logs"; }
    QString helpPage() const override { return "Minecraft-Logs"; }
    bool apply() override { return true; }
    bool shouldDisplay() const override { return true; }
    void retranslate() override;

    void openedImpl() override;
    void closedImpl() override;

   private slots:
    void refresh();
    void applyFilter();
    void deleteSelected();
    void clearLogs();
    void analyzeSelected();
    void compressSelected();
    void openLogsFolder();
    void openSelectedFile();
    void showSelectedInFolder();
    void openSelectedLog(QTreeWidgetItem* item, int column);
    void updateButtons();

   private:
    enum class FilterKind : int {
        All = 0,
        Client = 1,
        Server = 2,
        Recent = 3,
    };

    struct LogEntry {
        QString relativePath;
        QString absolutePath;
        QString fileName;
        bool server = false;
        qint64 size = 0;
        QDateTime modified;
    };

    QString logsRoot() const;
    void rebuildEntries();
    bool isServerLog(const QString& relativePath, const QString& fileName) const;
    QStringList selectedRelativePaths() const;

    BaseInstance* m_instance;
    QString m_logsRoot;
    QList<LogEntry> m_entries;

    QComboBox* m_filterCombo = nullptr;
    QTreeWidget* m_list = nullptr;
    QLabel* m_countLabel = nullptr;
    QPushButton* m_openFolderButton = nullptr;
    QPushButton* m_openLogButton = nullptr;
    QPushButton* m_showInFolderButton = nullptr;
    QPushButton* m_analyzeButton = nullptr;
    QPushButton* m_compressButton = nullptr;
    QPushButton* m_deleteSelectedButton = nullptr;
    QPushButton* m_clearLogsButton = nullptr;
    QFileSystemWatcher* m_watcher = nullptr;
    bool m_watching = false;
};
