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
#include <QHttpMultiPart>
#include <QHttpPart>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QPushButton>
#include <QTextDocument>
#include <QTreeWidget>
#include <QTranslator>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>

#include "Application.h"
#include "BaseInstance.h"
#include "DesktopServices.h"
#include "FileSystem.h"
#include "GZip.h"
#include "StringUtils.h"
#include "tasks/Task.h"
#include "ui/GuiUtil.h"
#include "ui/dialogs/ProgressDialog.h"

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
            { QStringLiteral("Analyze with mcdoctor.ai"), QStringLiteral("Анализировать с mcdoctor.ai") },
            { QStringLiteral("Upload the selected log to mcdoctor.ai and open the report in the browser"),
              QStringLiteral("Загрузить выбранный лог на mcdoctor.ai и открыть отчёт в браузере") },
            { QStringLiteral("MCDoctor analysis failed"), QStringLiteral("Ошибка анализа MCDoctor") },
            { QStringLiteral("Reading log..."), QStringLiteral("Чтение лога…") },
            { QStringLiteral("Uploading log to mcdoctor.ai..."), QStringLiteral("Загрузка лога на mcdoctor.ai…") },
            { QStringLiteral("Waiting for mcdoctor.ai analysis..."), QStringLiteral("Ожидание анализа mcdoctor.ai…") },
            { QStringLiteral("Could not open log file: %1"), QStringLiteral("Не удалось открыть лог: %1") },
            { QStringLiteral("Could not decompress log file: %1"), QStringLiteral("Не удалось распаковать лог: %1") },
            { QStringLiteral("The log is empty."), QStringLiteral("Лог пуст.") },
            { QStringLiteral("mcdoctor.ai request failed: %1"), QStringLiteral("Запрос к mcdoctor.ai не удался: %1") },
            { QStringLiteral("mcdoctor.ai rejected the log: it is too large for guest analysis. Try a smaller log, or open "
                             "mcdoctor.ai in a browser and sign in."),
              QStringLiteral("mcdoctor.ai отклонил лог: он слишком большой для гостевого анализа. Возьмите лог поменьше или "
                             "откройте mcdoctor.ai в браузере и войдите в аккаунт.") },
            { QStringLiteral("mcdoctor.ai rate limit reached. Try again later, or open mcdoctor.ai in a browser."),
              QStringLiteral("Достигнут лимит mcdoctor.ai. Попробуйте позже или откройте mcdoctor.ai в браузере.") },
            { QStringLiteral("mcdoctor.ai requires an account for this analysis. Open mcdoctor.ai in a browser to sign in."),
              QStringLiteral("Для этого анализа mcdoctor.ai нужен аккаунт. Откройте mcdoctor.ai в браузере и войдите.") },
            { QStringLiteral("mcdoctor.ai returned an error (HTTP %1): %2"),
              QStringLiteral("mcdoctor.ai вернул ошибку (HTTP %1): %2") },
            { QStringLiteral("mcdoctor.ai returned an error (HTTP %1)."), QStringLiteral("mcdoctor.ai вернул ошибку (HTTP %1).") },
            { QStringLiteral("mcdoctor.ai returned an error: %1"), QStringLiteral("mcdoctor.ai вернул ошибку: %1") },
            { QStringLiteral("mcdoctor.ai returned an empty report."), QStringLiteral("mcdoctor.ai вернул пустой отчёт.") },
            { QStringLiteral("Failed to save report: %1"), QStringLiteral("Не удалось сохранить отчёт: %1") },
            { QStringLiteral("Open mcdoctor.ai"), QStringLiteral("Открыть mcdoctor.ai") },
            { QStringLiteral("Report generated by mcdoctor.ai"), QStringLiteral("Отчёт сгенерирован mcdoctor.ai") },
        };
        const auto it = translations.constFind(QString::fromUtf8(sourceText));
        return it == translations.constEnd() ? QString() : it.value();
    }
};

QString stripHtmlToText(const QString& html)
{
    QTextDocument doc;
    doc.setHtml(html);
    return doc.toPlainText();
}

class McDoctorAnalyzeTask : public Task {
   public:
    explicit McDoctorAnalyzeTask(QString path) : m_path(std::move(path)) { setAbortable(true); }

    QString reportHtml() const { return m_reportHtml; }

    bool abort() override
    {
        if (m_reply != nullptr) {
            m_reply->disconnect(this);
            m_reply->abort();
            m_reply->deleteLater();
            m_reply = nullptr;
        }
        return Task::abort();
    }

   protected:
    void executeTask() override
    {
        setStatus(InstanceLogsPage::tr("Reading log..."));
        QFile file(m_path);
        if (!file.open(QFile::ReadOnly)) {
            emitFailed(InstanceLogsPage::tr("Could not open log file: %1").arg(m_path));
            return;
        }
        QByteArray data = file.readAll();
        file.close();

        QString uploadName = QFileInfo(m_path).fileName();
        if (uploadName.endsWith(QLatin1String(".gz"), Qt::CaseInsensitive)) {
            QByteArray uncompressed;
            if (!GZip::unzip(data, uncompressed)) {
                emitFailed(InstanceLogsPage::tr("Could not decompress log file: %1").arg(uploadName));
                return;
            }
            data = uncompressed;
            if (uploadName.endsWith(QLatin1String(".log.gz"), Qt::CaseInsensitive)) {
                uploadName.chop(3);
            } else {
                uploadName += QStringLiteral(".log");
            }
        }
        if (data.trimmed().isEmpty()) {
            emitFailed(InstanceLogsPage::tr("The log is empty."));
            return;
        }
        uploadName.replace('"', '_');

        QNetworkRequest request(QUrl(QStringLiteral("https://mcdoctor.ai/analyze")));
        request.setHeader(QNetworkRequest::UserAgentHeader, APPLICATION->getUserAgent().toUtf8());

        auto* multipart = new QHttpMultiPart(QHttpMultiPart::FormDataType);
        QHttpPart filePart;
        filePart.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("text/plain"));
        filePart.setHeader(QNetworkRequest::ContentDispositionHeader,
                           QString(R"(form-data; name="logfile"; filename="%1")").arg(uploadName));
        filePart.setBody(data);
        multipart->append(filePart);

        QHttpPart modePart;
        modePart.setHeader(QNetworkRequest::ContentDispositionHeader, QStringLiteral(R"(form-data; name="analysisMode")"));
        modePart.setBody("standard");
        multipart->append(modePart);

        setStatus(InstanceLogsPage::tr("Uploading log to mcdoctor.ai..."));
        setProgress(0, 100);
        m_reply = APPLICATION->network()->post(request, multipart);
        multipart->setParent(m_reply);

        connect(m_reply, &QNetworkReply::uploadProgress, this, [this](qint64 sent, qint64 total) {
            setProgress(static_cast<int>(sent), static_cast<int>(total > 0 ? total : 100));
            if (total > 0 && sent >= total) {
                setStatus(InstanceLogsPage::tr("Waiting for mcdoctor.ai analysis..."));
            }
        });
        connect(m_reply, &QNetworkReply::finished, this, [this] {
            QNetworkReply* reply = m_reply;
            m_reply = nullptr;
            if (!reply) {
                return;
            }
            reply->deleteLater();

            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const QByteArray body = reply->readAll();
            const auto error = reply->error();

            if (status == 0 && error != QNetworkReply::NoError) {
                emitFailed(InstanceLogsPage::tr("mcdoctor.ai request failed: %1").arg(reply->errorString()));
                return;
            }

            if (status != 200) {
                const QString errorText = stripHtmlToText(QString::fromUtf8(body)).trimmed();
                if (status == 413 || errorText.contains("too large", Qt::CaseInsensitive) ||
                    errorText.contains("exceeds", Qt::CaseInsensitive) || errorText.contains("1.5 MB", Qt::CaseInsensitive)) {
                    emitFailed(InstanceLogsPage::tr(
                        "mcdoctor.ai rejected the log: it is too large for guest analysis. Try a smaller log, or open mcdoctor.ai "
                        "in a browser and sign in."));
                } else if (status == 429 || errorText.contains("limit", Qt::CaseInsensitive)) {
                    emitFailed(InstanceLogsPage::tr(
                        "mcdoctor.ai rate limit reached. Try again later, or open mcdoctor.ai in a browser."));
                } else if (status == 401 || status == 402) {
                    emitFailed(InstanceLogsPage::tr(
                        "mcdoctor.ai requires an account for this analysis. Open mcdoctor.ai in a browser to sign in."));
                } else if (!errorText.isEmpty()) {
                    emitFailed(InstanceLogsPage::tr("mcdoctor.ai returned an error (HTTP %1): %2").arg(status).arg(errorText));
                } else {
                    emitFailed(InstanceLogsPage::tr("mcdoctor.ai returned an error (HTTP %1).").arg(status));
                }
                return;
            }

            const QString html = QString::fromUtf8(body).trimmed();
            if (!html.contains(QLatin1String("<h3"), Qt::CaseInsensitive)) {
                const QString errorText = stripHtmlToText(html).trimmed();
                if (!errorText.isEmpty()) {
                    emitFailed(InstanceLogsPage::tr("mcdoctor.ai returned an error: %1").arg(errorText));
                } else {
                    emitFailed(InstanceLogsPage::tr("mcdoctor.ai returned an empty report."));
                }
                return;
            }
            m_reportHtml = html;
            emitSucceeded();
        });
    }

   private:
    QString m_path;
    QString m_reportHtml;
    QNetworkReply* m_reply = nullptr;
};

QString buildMcDoctorReportHtml(const QString& reportHtml, const QString& logName)
{
    const QString escapedLogName = logName.toHtmlEscaped();
    return QStringLiteral(R"(<!DOCTYPE html>
<html lang="ru">
<head>
<meta charset="utf-8">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; style-src 'unsafe-inline'; img-src data:;">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>MCDoctor.ai — %1</title>
<style>
  :root { color-scheme: dark; }
  * { box-sizing: border-box; }
  body { margin: 0; padding: 32px 16px 48px; background: #0b1220; color: #e8eef7;
         font-family: Inter, "Noto Sans", "DejaVu Sans", Arial, sans-serif; line-height: 1.6; }
  .wrap { max-width: 900px; margin: 0 auto; }
  header { display: flex; flex-wrap: wrap; align-items: baseline; gap: 12px; margin-bottom: 18px; }
  .brand { font-size: 28px; font-weight: 800; letter-spacing: .5px; color: #fff; }
  .brand span { color: #7ad66a; }
  .logname { color: #9aa8c2; font-family: "JetBrains Mono", "DejaVu Sans Mono", monospace; font-size: 13px;
             background: #131c33; border: 1px solid #24304f; padding: 3px 8px; border-radius: 6px; }
  .site-link { margin-left: auto; color: #4fd8ff; text-decoration: none; font-size: 14px; }
  .site-link:hover { text-decoration: underline; }
  .card { background: #131c33; border: 1px solid #24304f; border-radius: 16px; padding: 26px 30px; }
  .card h3 { margin: 24px 0 10px; font-size: 20px; color: #7ad66a; }
  .card h3:first-child { margin-top: 0; }
  .card p { margin: 10px 0; color: #d7e0ef; }
  .card ul, .card ol { margin: 10px 0; padding-left: 24px; color: #d7e0ef; }
  .card li { margin: 6px 0; }
  .card strong { color: #fff; }
  .card code { background: #0b1220; border: 1px solid #24304f; border-radius: 5px; padding: 1px 5px;
               font-family: "JetBrains Mono", "DejaVu Sans Mono", monospace; font-size: 13px; }
  .card a { color: #4fd8ff; }
  footer { margin-top: 16px; color: #7f8da6; font-size: 12px; text-align: center; }
  footer a { color: #7ad66a; text-decoration: none; }
</style>
</head>
<body>
<div class="wrap">
  <header>
    <div class="brand">MCDoctor<span>.ai</span></div>
    <div class="logname">%1</div>
    <a class="site-link" href="https://mcdoctor.ai/">%2</a>
  </header>
  <main class="card">%3</main>
  <footer>%4 · <a href="https://mcdoctor.ai/">mcdoctor.ai</a></footer>
</div>
</body>
</html>)")
        .arg(escapedLogName, InstanceLogsPage::tr("Open mcdoctor.ai"), reportHtml,
             InstanceLogsPage::tr("Report generated by mcdoctor.ai"));
}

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

    m_analyzeButton = new QPushButton(tr("Analyze with mcdoctor.ai"), this);
    m_analyzeButton->setToolTip(tr("Upload the selected log to mcdoctor.ai and open the report in the browser"));
    bottomLayout->addWidget(m_analyzeButton);

    m_deleteSelectedButton = new QPushButton(tr("Delete Selected"), this);
    m_deleteSelectedButton->setToolTip(tr("Delete the selected logs"));
    bottomLayout->addWidget(m_deleteSelectedButton);

    m_clearLogsButton = new QPushButton(tr("Clear Logs"), this);
    m_clearLogsButton->setToolTip(tr("Delete all logs"));
    bottomLayout->addWidget(m_clearLogsButton);
    layout->addLayout(bottomLayout);

    connect(m_filterCombo, &QComboBox::currentIndexChanged, this, [this] { applyFilter(); });
    connect(m_openFolderButton, &QPushButton::clicked, this, &InstanceLogsPage::openLogsFolder);
    connect(m_analyzeButton, &QPushButton::clicked, this, &InstanceLogsPage::analyzeSelected);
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
    if (m_analyzeButton) {
        // The site analyzes a single log at a time.
        m_analyzeButton->setEnabled(m_list && m_list->selectedItems().size() == 1);
    }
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

void InstanceLogsPage::analyzeSelected()
{
    if (!m_list || m_list->selectedItems().size() != 1) {
        return;
    }
    auto* item = m_list->selectedItems().first();
    const QString path = item->data(0, Qt::UserRole).toString();
    const QString logName = item->data(0, Qt::UserRole + 1).toString();
    if (path.isEmpty() || !QFileInfo::exists(path)) {
        return;
    }

    auto task = std::make_unique<McDoctorAnalyzeTask>(path);
    auto* taskPtr = task.get();
    ProgressDialog progressDialog(this);
    progressDialog.setWindowTitle(tr("Analyze with mcdoctor.ai"));
    progressDialog.showSkipButton();
    if (progressDialog.execWithTask(std::move(task)) != QDialog::Accepted) {
        if (taskPtr->getState() == Task::State::AbortedByUser) {
            return;
        }
        const auto reason = taskPtr->failReason();
        if (!reason.isEmpty()) {
            QMessageBox::warning(this, tr("MCDoctor analysis failed"), reason);
        }
        return;
    }

    const QString reportHtml = taskPtr->reportHtml();
    const QString reportDir = FS::PathCombine(QDir::tempPath(), QStringLiteral("prismlauncher-mcdoctor"));
    QDir().mkpath(reportDir);
    const QString reportPath =
        FS::PathCombine(reportDir, QStringLiteral("mcdoctor-report-%1.html").arg(QDateTime::currentMSecsSinceEpoch()));
    QFile reportFile(reportPath);
    if (!reportFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::warning(this, tr("MCDoctor analysis failed"),
                             tr("Failed to save report: %1").arg(reportFile.errorString()));
        return;
    }
    reportFile.write(buildMcDoctorReportHtml(reportHtml, logName).toUtf8());
    reportFile.close();
    DesktopServices::openUrl(QUrl::fromLocalFile(reportPath));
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
    m_analyzeButton->setText(tr("Analyze with mcdoctor.ai"));
    m_analyzeButton->setToolTip(tr("Upload the selected log to mcdoctor.ai and open the report in the browser"));
    m_openFolderButton->setText(tr("Open Folder"));
    m_openFolderButton->setToolTip(tr("Open the logs folder in the system file manager."));
    m_deleteSelectedButton->setText(tr("Delete Selected"));
    m_deleteSelectedButton->setToolTip(tr("Delete the selected logs"));
    m_clearLogsButton->setText(tr("Clear Logs"));
    m_clearLogsButton->setToolTip(tr("Delete all logs"));
    applyFilter();
}
