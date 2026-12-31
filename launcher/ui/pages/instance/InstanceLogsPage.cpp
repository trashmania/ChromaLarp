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
#if defined(WITH_QTDBUS)
#include <QDBusConnection>
#include <QDBusMessage>
#endif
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
#include <QSet>
#include <QProcess>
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
            { QStringLiteral("Open Log"), QStringLiteral("Открыть лог") },
            { QStringLiteral("Open the selected log in the default application"),
              QStringLiteral("Открыть выбранный лог в приложении по умолчанию") },
            { QStringLiteral("Show in Folder"), QStringLiteral("Показать в папке") },
            { QStringLiteral("Open the folder containing the selected log"),
              QStringLiteral("Открыть папку с выбранным логом") },
            { QStringLiteral("Opening mcdoctor.ai in the browser and showing the log in the folder..."),
              QStringLiteral("Открываю mcdoctor.ai в браузере и показываю лог в папке...") },
            { QStringLiteral("Delete Selected"), QStringLiteral("Удалить выбранные") },
            { QStringLiteral("Clear Logs"), QStringLiteral("Очистить логи") },
            { QStringLiteral("Name"), QStringLiteral("Имя") },
            { QStringLiteral("Type"), QStringLiteral("Тип") },
            { QStringLiteral("Size"), QStringLiteral("Размер") },
            { QStringLiteral("Modified"), QStringLiteral("Изменён") },
            { QStringLiteral("Client"), QStringLiteral("Клиент") },
            { QStringLiteral("Server"), QStringLiteral("Сервер") },
            { QStringLiteral("Compressed"), QStringLiteral("Сжатый") },
            { QStringLiteral("This log is already compressed. Choose the original log file."),
              QStringLiteral("Этот лог уже сжат. Выберите исходный лог.") },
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
            { QStringLiteral("Compress to 1.5 MB"), QStringLiteral("Сжать до 1.5 МБ") },
            { QStringLiteral("Remove extra whitespace and initialization noise, save a compressed log copy no larger than 1.5 MB"),
              QStringLiteral("Убрать лишние пробелы и шум инициализации, сохранить копию лога не больше 1.5 МБ") },
            { QStringLiteral("Log compression"), QStringLiteral("Сжатие лога") },
            { QStringLiteral("Compressed log saved: %1\n%2 → %3\nLines: %4 → %5"),
              QStringLiteral("Сжатый лог сохранён: %1\n%2 → %3\nСтрок: %4 → %5") },
            { QStringLiteral("Could not save compressed log: %1"), QStringLiteral("Не удалось сохранить сжатый лог: %1") },
            { QStringLiteral("MCDoctor analysis failed"), QStringLiteral("Ошибка анализа MCDoctor") },
            { QStringLiteral("Reading log..."), QStringLiteral("Чтение лога…") },
            { QStringLiteral("Uploading log to mcdoctor.ai..."), QStringLiteral("Загрузка лога на mcdoctor.ai…") },
            { QStringLiteral("Waiting for mcdoctor.ai analysis..."), QStringLiteral("Ожидание анализа mcdoctor.ai…") },
            { QStringLiteral("Could not open log file: %1"), QStringLiteral("Не удалось открыть лог: %1") },
            { QStringLiteral("Could not decompress log file: %1"), QStringLiteral("Не удалось распаковать лог: %1") },
            { QStringLiteral("The log is empty."), QStringLiteral("Лог пуст.") },
            { QStringLiteral("mcdoctor.ai request failed: %1"), QStringLiteral("Запрос к mcdoctor.ai не удался: %1") },
            { QStringLiteral("mcdoctor.ai rejected the log: it is too large for guest analysis. Use \"Compress to 1.5 MB\" "
                             "first, or open mcdoctor.ai in a browser and sign in."),
              QStringLiteral("mcdoctor.ai отклонил лог: он слишком большой для гостевого анализа. Сначала нажмите «Сжать до "
                             "1.5 МБ» или откройте mcdoctor.ai в браузере и войдите в аккаунт.") },
            { QStringLiteral("mcdoctor.ai rate limit reached. Try again later."),
              QStringLiteral("Достигнут лимит mcdoctor.ai. Попробуйте позже.") },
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

constexpr qsizetype MCDOCTOR_MAX_LOG_BYTES = 1500000;

bool readLogContent(const QString& path, QByteArray& data, QString& error)
{
    QFile file(path);
    if (!file.open(QFile::ReadOnly)) {
        error = InstanceLogsPage::tr("Could not open log file: %1").arg(path);
        return false;
    }
    data = file.readAll();
    file.close();

    if (path.endsWith(QLatin1String(".gz"), Qt::CaseInsensitive)) {
        QByteArray uncompressed;
        if (!GZip::unzip(data, uncompressed)) {
            error = InstanceLogsPage::tr("Could not decompress log file: %1").arg(QFileInfo(path).fileName());
            return false;
        }
        data = uncompressed;
    }
    if (data.trimmed().isEmpty()) {
        error = InstanceLogsPage::tr("The log is empty.");
        return false;
    }
    return true;
}

void showInFileManager(const QString& filePath)
{
    QFileInfo info(filePath);
    if (!info.exists()) {
        return;
    }
    const QString folder = info.absolutePath();
    QDir().mkpath(folder);
#if defined(Q_OS_WIN)
    const QString nativePath = QDir::toNativeSeparators(info.absoluteFilePath());
    if (QProcess::startDetached(QStringLiteral("explorer.exe"), { QStringLiteral("/select,"), nativePath })) {
        return;
    }
#endif
#if defined(WITH_QTDBUS)
    if (QDBusConnection::sessionBus().isConnected()) {
        QDBusMessage message = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.FileManager1"),
                                                              QStringLiteral("/org/freedesktop/FileManager1"),
                                                              QStringLiteral("org.freedesktop.FileManager1"),
                                                              QStringLiteral("ShowItems"));
        message << QStringList{ QUrl::fromLocalFile(info.absoluteFilePath()).toString() } << QString();
        const QDBusMessage reply = QDBusConnection::sessionBus().call(message, QDBus::Block, 1000);
        if (reply.type() == QDBusMessage::ReplyMessage) {
            return;
        }
    }
#endif
    DesktopServices::openPath(folder, true);
}

QString uploadNameForLog(const QString& path)
{
    QString name = QFileInfo(path).fileName();
    if (name.endsWith(QLatin1String(".log.gz"), Qt::CaseInsensitive)) {
        name.chop(3);
    } else if (name.endsWith(QLatin1String(".gz"), Qt::CaseInsensitive)) {
        name.chop(3);
        name += QStringLiteral(".log");
    }
    name.replace('"', '_');
    return name;
}

bool isHighPriorityLogLine(const QString& line)
{
    static const QRegularExpression high(
        QStringLiteral(R"((?i)\b(error|errors|exception|exceptions|fatal|crash|crashed|fail|failed|failure|warn|warning|severe|panic|caught|throwing|throw|unable|could not|couldn't|invalid|missing|incompatible|conflict|refused|denied|broken|corrupt|traceback|caused by|suppressed|unsupported|unrecognized|outofmemory|timeout|timed out|not found|no such|unsatisfied|noclassdeffound|classnotfound|nosuchmethod|nosuchfield|stack ?trace)\b)"));
    static const QRegularExpression crashReport(
        QStringLiteral(R"((?i)^(description:|time:|minecraft version:|java version:|operating system:|launched version:|java vm name:|-- ))"));
    return line.contains(high) || line.startsWith(QLatin1String("at ")) || line.contains(QLatin1String(".java:")) ||
           line.startsWith(QLatin1String("Caused by:")) || line.startsWith(QLatin1String("Suppressed:")) ||
           crashReport.match(line).hasMatch();
}

struct CompressedLog {
    QByteArray data;
    int totalLines = 0;
    int keptLines = 0;
};

struct LogSummary {
    QString minecraftVersion;
    QString loader;
    QString javaVersion;
    QStringList mods;
};

LogSummary extractLogSummary(const QList<QString>& rawLines)
{
    // Minecraft version
    static const QRegularExpression mcCrash(QStringLiteral(R"(Minecraft Version:\s*([^\s,\r\n]+))"),
                                            QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression mcFml(QStringLiteral(R"(--fml\.mcVersion,\s*([^,\]\s]+))"));
    static const QRegularExpression mcFabric(QStringLiteral(R"(Loading Minecraft\s+([^\s,\r\n]+))"),
                                             QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression mcArg(QStringLiteral(R"(--version,\s*([^,\]\s]+))"));
    // Loader version
    static const QRegularExpression loaderNeo(QStringLiteral(R"(--fml\.neoForgeVersion,\s*([^,\]\s]+))"));
    static const QRegularExpression loaderForge(QStringLiteral(R"(--fml\.forgeVersion,\s*([^,\]\s]+))"));
    static const QRegularExpression loaderFabric(QStringLiteral(R"(Fabric Loader\s+([0-9][^\s,)\]]*))"),
                                                 QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression loaderQuilt(QStringLiteral(R"(Quilt Loader\s+([0-9][^\s,)\]]*))"),
                                                QRegularExpression::CaseInsensitiveOption);
    // Java version
    static const QRegularExpression javaCrash(QStringLiteral(R"(Java Version:\s*([^,\r\n]+)(?:,\s*([^\r\n]+))?)"),
                                              QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression javaLauncher(
        QStringLiteral(R"(starting:\s*java version\s+([^\s]+)\s+by\s+([^;\r\n]+))"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression javaJvm(QStringLiteral(R"(JVM identified as\s+(.+))"),
                                            QRegularExpression::CaseInsensitiveOption);
    // Mod lists
    static const QRegularExpression modFound(QStringLiteral(R"re(Found mod file\s+"([^"]+)")re"));
    static const QRegularExpression fabricHeader(QStringLiteral(R"(Loading\s+\d+\s+mods:)"),
                                                 QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression fabricMod(QStringLiteral(R"((?:^|[:]\s*)\s*-\s+([A-Za-z0-9_.-]+)(?:\s+([^\s,]+))?)"));

    LogSummary summary;
    QString mcCrashVersion, mcFmlVersion, mcFabricVersion, mcArgVersion;
    QString loaderNeoVersion, loaderForgeVersion, loaderFabricVersion, loaderQuiltVersion;
    QString javaCrashText, javaLauncherText, javaJvmText;
    QSet<QString> seenMods;
    bool inFabricMods = false;

    auto addMod = [&](QString name) {
        name = name.trimmed();
        if (name.endsWith(QLatin1String(".jar"), Qt::CaseInsensitive)) {
            name.chop(4);
        }
        if (name.isEmpty()) {
            return;
        }
        const QString key = name.toLower();
        if (seenMods.contains(key)) {
            return;
        }
        seenMods.insert(key);
        summary.mods.append(name);
    };

    for (const QString& rawLine : rawLines) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty()) {
            continue;
        }

        if (line.contains(QLatin1String("Minecraft Version:"))) {
            if (auto match = mcCrash.match(line); match.hasMatch() && mcCrashVersion.isEmpty()) {
                mcCrashVersion = match.captured(1).trimmed();
            }
        }
        if (mcFmlVersion.isEmpty() && line.contains(QLatin1String("--fml.mcVersion"))) {
            if (auto match = mcFml.match(line); match.hasMatch()) {
                mcFmlVersion = match.captured(1).trimmed();
            }
        }
        if (mcArgVersion.isEmpty() && line.contains(QLatin1String("--version,"))) {
            if (auto match = mcArg.match(line); match.hasMatch()) {
                mcArgVersion = match.captured(1).trimmed();
            }
        }
        if (mcFabricVersion.isEmpty() && line.contains(QLatin1String("Loading Minecraft"))) {
            if (auto match = mcFabric.match(line); match.hasMatch()) {
                mcFabricVersion = match.captured(1).trimmed();
            }
        }

        if (loaderNeoVersion.isEmpty() && line.contains(QLatin1String("--fml.neoForgeVersion"))) {
            if (auto match = loaderNeo.match(line); match.hasMatch()) {
                loaderNeoVersion = match.captured(1).trimmed();
            }
        }
        if (loaderForgeVersion.isEmpty() && line.contains(QLatin1String("--fml.forgeVersion"))) {
            if (auto match = loaderForge.match(line); match.hasMatch()) {
                loaderForgeVersion = match.captured(1).trimmed();
            }
        }
        if (loaderFabricVersion.isEmpty() && line.contains(QLatin1String("Fabric Loader"))) {
            if (auto match = loaderFabric.match(line); match.hasMatch()) {
                loaderFabricVersion = match.captured(1).trimmed();
            }
        }
        if (loaderQuiltVersion.isEmpty() && line.contains(QLatin1String("Quilt Loader"))) {
            if (auto match = loaderQuilt.match(line); match.hasMatch()) {
                loaderQuiltVersion = match.captured(1).trimmed();
            }
        }

        if (javaCrashText.isEmpty() && line.contains(QLatin1String("Java Version:"))) {
            if (auto match = javaCrash.match(line); match.hasMatch()) {
                const QString version = match.captured(1).trimmed();
                const QString vendor = match.captured(2).trimmed();
                javaCrashText = vendor.isEmpty() ? version : QStringLiteral("%1 (%2)").arg(version, vendor);
            }
        }
        if (javaLauncherText.isEmpty() && line.contains(QLatin1String("java version"))) {
            if (auto match = javaLauncher.match(line); match.hasMatch()) {
                javaLauncherText = QStringLiteral("%1 (%2)").arg(match.captured(1).trimmed(), match.captured(2).trimmed());
            }
        }
        if (javaJvmText.isEmpty() && line.contains(QLatin1String("JVM identified as"))) {
            if (auto match = javaJvm.match(line); match.hasMatch()) {
                javaJvmText = match.captured(1).trimmed();
            }
        }

        if (line.contains(QLatin1String("Found mod file"))) {
            if (!line.contains(QLatin1String("jarinjar")) && !line.contains(QLatin1String("parent:")) &&
                !line.contains(QLatin1String("PathBasedLocator")) && !line.contains(QLatin1String("production client provider")) &&
                !line.contains(QLatin1String("SodiumServiceModLocator"))) {
                if (auto match = modFound.match(line); match.hasMatch()) {
                    addMod(match.captured(1));
                }
            }
        }

        if (fabricHeader.match(line).hasMatch()) {
            inFabricMods = true;
            continue;
        }
        if (inFabricMods) {
            if (auto match = fabricMod.match(line); match.hasMatch()) {
                const QString modId = match.captured(1);
                const QString modVersion = match.captured(2);
                addMod(modVersion.isEmpty() ? modId : QStringLiteral("%1@%2").arg(modId, modVersion));
            } else {
                inFabricMods = false;
            }
        }
    }

    summary.minecraftVersion = !mcCrashVersion.isEmpty() ? mcCrashVersion
                               : !mcFmlVersion.isEmpty() ? mcFmlVersion
                               : !mcFabricVersion.isEmpty() ? mcFabricVersion
                                                            : mcArgVersion;
    if (!loaderNeoVersion.isEmpty()) {
        summary.loader = QStringLiteral("NeoForge %1").arg(loaderNeoVersion);
    } else if (!loaderForgeVersion.isEmpty()) {
        summary.loader = QStringLiteral("Forge %1").arg(loaderForgeVersion);
    } else if (!loaderFabricVersion.isEmpty()) {
        summary.loader = QStringLiteral("Fabric Loader %1").arg(loaderFabricVersion);
    } else if (!loaderQuiltVersion.isEmpty()) {
        summary.loader = QStringLiteral("Quilt Loader %1").arg(loaderQuiltVersion);
    }
    summary.javaVersion = !javaCrashText.isEmpty() ? javaCrashText : !javaLauncherText.isEmpty() ? javaLauncherText : javaJvmText;
    if (summary.mods.size() > 1) {
        std::sort(summary.mods.begin(), summary.mods.end(), [](const QString& a, const QString& b) {
            return a.compare(b, Qt::CaseInsensitive) < 0;
        });
    }
    return summary;
}

QStringList buildSummaryLines(const LogSummary& summary)
{
    if (summary.minecraftVersion.isEmpty() && summary.loader.isEmpty() && summary.javaVersion.isEmpty() &&
        summary.mods.isEmpty()) {
        return {};
    }
    QStringList lines;
    lines.append(QStringLiteral("==== BUILD SUMMARY (auto-extracted) ===="));
    if (!summary.minecraftVersion.isEmpty()) {
        lines.append(QStringLiteral("Minecraft version: %1").arg(summary.minecraftVersion));
    }
    if (!summary.loader.isEmpty()) {
        lines.append(QStringLiteral("Loader: %1").arg(summary.loader));
    }
    if (!summary.javaVersion.isEmpty()) {
        lines.append(QStringLiteral("Java version: %1").arg(summary.javaVersion));
    }
    if (!summary.mods.isEmpty()) {
        QString modsText = summary.mods.join(QStringLiteral(", "));
        if (modsText.size() > 150000) {
            modsText = modsText.left(150000) + QStringLiteral(", ...");
        }
        lines.append(QStringLiteral("Mods (%1): %2").arg(summary.mods.size()).arg(modsText));
    }
    lines.append(QStringLiteral("==== END BUILD SUMMARY ===="));
    return lines;
}

CompressedLog compressLogForMcDoctor(const QByteArray& rawData, qsizetype maxBytes = MCDOCTOR_MAX_LOG_BYTES)
{
    static const QRegularExpression ansi(QStringLiteral(R"(\x1B\[[0-9;?]*[ -/]*[@-~])"));
    static const QRegularExpression whitespace(QStringLiteral(R"(\s+)"));

    // Obvious vanilla/rendering/resource initialization noise.
    static const QRegularExpression vanillaNoise(QStringLiteral(
        R"((?i)(?:\breloading resource ?manager\b|\bloaded \d+ (?:recipes|advancements|tags)\b|\bstitching\b|\btexture atlas\b|\bsound engine\b|\bopenal\b|\bnarrator\b|\blwjgl\b|\bbackend library\b|\bsetting user\b|\benvironment:\s|\blanguage:\s|\b(?:textures?|models?|atlas|recipes?|tags?|advancements?|loot tables?|biomes?|dimensions?|registr(?:y|ies)|capabilit(?:y|ies)|sounds?|music|fonts?|shaders?|resource packs?|screens?|window|display|keybinds?|gamerenderer|rendersystem)\b))"));
    // Broader initialization / bookkeeping lines used only when still over the limit.
    static const QRegularExpression initNoise(QStringLiteral(
        R"((?i)(?:\b(?:loading|loaded|unloading|initializ\w*|register(?:ing|ed)?|starting|started|preparing|prepared|setting up|set up|setup|creat(?:ing|ed)|generat(?:ing|ed)|scanning|discover(?:ing|ed|y)?|reading|parsing|configur\w*|enabling|disabled?|enabled?|relo(?:ading|aded)|stitch(?:ing|ed)|baking|baked|collect(?:ing|ed)|mapping|resolv(?:ing|ed)|found|construct(?:ing|ed)|inject(?:ing|ed)|appl(?:ying|ied)|patch(?:ing|ed)|transform(?:ing|ed)|compil(?:ing|ed)|index(?:ing|ed)|preload(?:ing|ed)?|warming|bootstrap\w*|search(?:ing|ed)|check(?:ing|ed)|verif(?:ying|ied)|validat(?:ing|ed)|launch(?:ing|ed)?|allocat(?:ing|ed)|bind(?:ing|ing)?|saving|saved|opening|opened|closing|closed)\b))"));

    struct Line {
        QString text;
        bool highPriority = false;
    };

    const auto rawLines = QString::fromUtf8(rawData).split(QLatin1Char('\n'));
    const LogSummary summary = extractLogSummary(rawLines);
    const QStringList summaryLines = buildSummaryLines(summary);
    const QByteArray summaryBytes = summaryLines.join(QLatin1Char('\n')).toUtf8();
    qsizetype logBudget = maxBytes - summaryBytes.size() - (summaryLines.isEmpty() ? 0 : 1);
    if (logBudget < 0) {
        logBudget = 0;
    }

    QList<Line> lines;
    lines.reserve(rawLines.size());
    for (QString line : rawLines) {
        line.remove(ansi);
        line.replace(whitespace, QStringLiteral(" "));
        line = line.trimmed();
        if (line.isEmpty()) {
            continue;
        }
        lines.append({ std::move(line), false });
    }
    const int totalLines = lines.size();
    for (auto& line : lines) {
        line.highPriority = isHighPriorityLogLine(line.text);
    }

    auto lineCost = [](const QString& text) { return text.toUtf8().size() + 1; };
    auto totalCost = [&lineCost](const QList<Line>& list) {
        qsizetype total = 0;
        for (const auto& line : list) {
            total += lineCost(line.text);
        }
        return total;
    };

    auto filterNoise = [](const QList<Line>& input, const QRegularExpression& noise) {
        QList<Line> output;
        output.reserve(input.size());
        for (const auto& line : input) {
            if (line.highPriority || !noise.match(line.text).hasMatch()) {
                output.append(line);
            }
        }
        return output;
    };

    lines = filterNoise(lines, vanillaNoise);
    if (totalCost(lines) > logBudget) {
        lines = filterNoise(lines, initNoise);
    }

    QStringList kept;
    if (totalCost(lines) <= logBudget) {
        kept.reserve(lines.size());
        for (const auto& line : lines) {
            kept.append(line.text);
        }
    } else if (logBudget > 0) {
        // Keep all important lines (from the end if even they don't fit), then fill the
        // remaining budget with context lines from the end of the log (crash area).
        QList<bool> keep(lines.size(), false);
        qsizetype budget = logBudget;
        for (int i = static_cast<int>(lines.size()) - 1; i >= 0; --i) {
            if (!lines.at(i).highPriority) {
                continue;
            }
            const qsizetype cost = lineCost(lines.at(i).text);
            if (cost <= budget) {
                keep[i] = true;
                budget -= cost;
            }
        }
        for (int i = static_cast<int>(lines.size()) - 1; i >= 0; --i) {
            if (lines.at(i).highPriority) {
                continue;
            }
            const qsizetype cost = lineCost(lines.at(i).text);
            if (cost <= budget) {
                keep[i] = true;
                budget -= cost;
            }
        }
        for (int i = 0; i < lines.size(); ++i) {
            if (keep.at(i)) {
                kept.append(lines.at(i).text);
            }
        }
        if (kept.isEmpty() && !lines.isEmpty()) {
            kept.append(lines.last().text);
        }
    }

    QStringList outputLines = summaryLines;
    outputLines.append(kept);
    QByteArray result = outputLines.join(QLatin1Char('\n')).toUtf8();
    if (result.size() > maxBytes) {
        result.truncate(maxBytes);
        while (!result.isEmpty() && (static_cast<unsigned char>(result.back()) & 0xC0) == 0x80) {
            result.chop(1);
        }
        if (!result.isEmpty() && (static_cast<unsigned char>(result.back()) & 0x80) != 0) {
            result.chop(1);
        }
    }
    return { std::move(result), totalLines, static_cast<int>(outputLines.size()) };
}

class McDoctorAnalyzeTask : public Task {
   public:
    explicit McDoctorAnalyzeTask(QString path) : m_path(std::move(path)) { setAbortable(true); }

    QString reportHtml() const { return m_reportHtml; }
    bool shouldOpenBrowserFallback() const { return m_browserFallback; }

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
        QByteArray data;
        QString error;
        if (!readLogContent(m_path, data, error)) {
            emitFailed(error);
            return;
        }
        const QString uploadName = uploadNameForLog(m_path);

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
                m_browserFallback = true;
                emitFailed(InstanceLogsPage::tr("mcdoctor.ai request failed: %1").arg(reply->errorString()));
                return;
            }

            if (status != 200) {
                m_browserFallback = true;
                const QString errorText = stripHtmlToText(QString::fromUtf8(body)).trimmed();
                if (status == 413 || errorText.contains("too large", Qt::CaseInsensitive) ||
                    errorText.contains("exceeds", Qt::CaseInsensitive) || errorText.contains("1.5 MB", Qt::CaseInsensitive)) {
                    emitFailed(InstanceLogsPage::tr(
                        "mcdoctor.ai rejected the log: it is too large for guest analysis. Use \"Compress to 1.5 MB\" "
                        "first, or open mcdoctor.ai in a browser and sign in."));
                } else if (status == 429 || errorText.contains("limit", Qt::CaseInsensitive)) {
                    emitFailed(InstanceLogsPage::tr("mcdoctor.ai rate limit reached. Try again later."));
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
                m_browserFallback = true;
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
    bool m_browserFallback = false;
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

    m_showInFolderButton = new QPushButton(tr("Show in Folder"), this);
    m_showInFolderButton->setToolTip(tr("Open the folder containing the selected log"));
    topLayout->addWidget(m_showInFolderButton);

    m_openLogButton = new QPushButton(tr("Open Log"), this);
    m_openLogButton->setToolTip(tr("Open the selected log in the default application"));
    topLayout->addWidget(m_openLogButton);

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

    m_compressButton = new QPushButton(tr("Compress to 1.5 MB"), this);
    m_compressButton->setToolTip(
        tr("Remove extra whitespace and initialization noise, save a compressed log copy no larger than 1.5 MB"));
    bottomLayout->addWidget(m_compressButton);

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
    connect(m_showInFolderButton, &QPushButton::clicked, this, &InstanceLogsPage::showSelectedInFolder);
    connect(m_openLogButton, &QPushButton::clicked, this, &InstanceLogsPage::openSelectedFile);
    connect(m_openFolderButton, &QPushButton::clicked, this, &InstanceLogsPage::openLogsFolder);
    connect(m_compressButton, &QPushButton::clicked, this, &InstanceLogsPage::compressSelected);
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
        const bool isCompressed = entry.fileName.endsWith(QLatin1String(".compressed.log"), Qt::CaseInsensitive);
        item->setText(1, isCompressed ? tr("Compressed") : (entry.server ? tr("Server") : tr("Client")));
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
    const bool singleSelection = m_list && m_list->selectedItems().size() == 1;
    if (m_showInFolderButton) {
        m_showInFolderButton->setEnabled(singleSelection);
    }
    if (m_openLogButton) {
        m_openLogButton->setEnabled(singleSelection);
    }
    if (m_compressButton) {
        m_compressButton->setEnabled(singleSelection);
    }
    if (m_analyzeButton) {
        // The site analyzes a single log at a time.
        m_analyzeButton->setEnabled(singleSelection);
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

void InstanceLogsPage::compressSelected()
{
    if (!m_list || m_list->selectedItems().size() != 1) {
        return;
    }
    auto* item = m_list->selectedItems().first();
    const QString path = item->data(0, Qt::UserRole).toString();
    if (path.isEmpty() || !QFileInfo::exists(path)) {
        return;
    }

    QByteArray rawData;
    QString error;
    if (!readLogContent(path, rawData, error)) {
        QMessageBox::warning(this, tr("Log compression"), error);
        return;
    }

    const CompressedLog compressed = compressLogForMcDoctor(rawData);
    if (compressed.data.isEmpty()) {
        QMessageBox::warning(this, tr("Log compression"), tr("The log is empty."));
        return;
    }

    const QFileInfo sourceInfo(path);
    if (sourceInfo.fileName().endsWith(QLatin1String(".compressed.log"), Qt::CaseInsensitive)) {
        QMessageBox::information(this, tr("Log compression"), tr("This log is already compressed. Choose the original log file."));
        return;
    }
    QString baseName = sourceInfo.fileName();
    if (baseName.endsWith(QLatin1String(".log.gz"), Qt::CaseInsensitive)) {
        baseName.chop(7);
    } else if (baseName.endsWith(QLatin1String(".log"), Qt::CaseInsensitive)) {
        baseName.chop(4);
    } else if (baseName.endsWith(QLatin1String(".gz"), Qt::CaseInsensitive)) {
        baseName.chop(3);
    }

    // Never write into the original log file or into the same folder under a
    // name that could be mistaken for it: compressed copies live in
    // logs/compressed/ and are only created when the user presses the button.
    QDir compressedDir(QDir(m_logsRoot).filePath(QStringLiteral("compressed")));
    if (!QDir().mkpath(compressedDir.absolutePath())) {
        QMessageBox::warning(this, tr("Log compression"), tr("Could not save compressed log: %1").arg(compressedDir.absolutePath()));
        return;
    }
    QString outputPath = compressedDir.filePath(baseName + QStringLiteral(".compressed.log"));
    if (QFileInfo(outputPath).absoluteFilePath().compare(sourceInfo.absoluteFilePath(), Qt::CaseInsensitive) == 0) {
        outputPath = compressedDir.filePath(
            QStringLiteral("%1.%2.compressed.log").arg(baseName, QString::number(QDateTime::currentMSecsSinceEpoch())));
    }

    QFile output(outputPath);
    if (!output.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::warning(this, tr("Log compression"), tr("Could not save compressed log: %1").arg(output.errorString()));
        return;
    }
    output.write(compressed.data);
    output.close();

    refresh();
    const QString relativeOutput = QDir(m_logsRoot).relativeFilePath(outputPath);
    // Do not auto-select the compressed copy: keep the user's original log
    // selection so latest.log never appears to have been replaced.

    QMessageBox::information(
        this, tr("Log compression"),
        tr("Compressed log saved: %1\n%2 → %3\nLines: %4 → %5")
            .arg(relativeOutput, StringUtils::humanReadableFileSize(rawData.size()),
                 StringUtils::humanReadableFileSize(compressed.data.size()))
            .arg(compressed.totalLines)
            .arg(compressed.keptLines));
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
        const bool browserFallback = taskPtr->shouldOpenBrowserFallback();
        if (browserFallback) {
            // Browser cannot receive the file programmatically, so open the site and
            // reveal the log in the file manager for a quick drag & drop.
            DesktopServices::openUrl(QUrl(QStringLiteral("https://mcdoctor.ai/")));
            showInFileManager(path);
        }
        if (!reason.isEmpty()) {
            QString message = reason;
            if (browserFallback) {
                message += QStringLiteral("\n\n") + tr("Opening mcdoctor.ai in the browser and showing the log in the folder...");
            }
            QMessageBox::warning(this, tr("MCDoctor analysis failed"), message);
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

void InstanceLogsPage::openSelectedFile()
{
    if (!m_list || m_list->selectedItems().size() != 1) {
        return;
    }
    const QString path = m_list->selectedItems().first()->data(0, Qt::UserRole).toString();
    if (!path.isEmpty() && QFileInfo::exists(path)) {
        if (!DesktopServices::openPath(QFileInfo(path), false)) {
#if defined(Q_OS_WIN)
            // No association for .log files: fall back to classic Notepad.
            QProcess::startDetached(QStringLiteral("notepad.exe"), { QDir::toNativeSeparators(path) });
#endif
        }
    }
}

void InstanceLogsPage::showSelectedInFolder()
{
    if (!m_list || m_list->selectedItems().size() != 1) {
        return;
    }
    const QString path = m_list->selectedItems().first()->data(0, Qt::UserRole).toString();
    if (!path.isEmpty()) {
        showInFileManager(path);
    }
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
    m_compressButton->setText(tr("Compress to 1.5 MB"));
    m_compressButton->setToolTip(
        tr("Remove extra whitespace and initialization noise, save a compressed log copy no larger than 1.5 MB"));
    m_analyzeButton->setText(tr("Analyze with mcdoctor.ai"));
    m_analyzeButton->setToolTip(tr("Upload the selected log to mcdoctor.ai and open the report in the browser"));
    m_showInFolderButton->setText(tr("Show in Folder"));
    m_showInFolderButton->setToolTip(tr("Open the folder containing the selected log"));
    m_openLogButton->setText(tr("Open Log"));
    m_openLogButton->setToolTip(tr("Open the selected log in the default application"));
    m_openFolderButton->setText(tr("Open Folder"));
    m_openFolderButton->setToolTip(tr("Open the logs folder in the system file manager."));
    m_deleteSelectedButton->setText(tr("Delete Selected"));
    m_deleteSelectedButton->setToolTip(tr("Delete the selected logs"));
    m_clearLogsButton->setText(tr("Clear Logs"));
    m_clearLogsButton->setToolTip(tr("Delete all logs"));
    applyFilter();
}
