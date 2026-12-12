#include "bbtkmapsync.h"
#include "documentmanager.h"
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QProcessEnvironment>
#include <QDesktopServices>
#include <QUrl>
#include <QUuid>
#include <QTimer>
#include <QSettings>

namespace {
QString localPath(const QVariant &value) {
    const QString text = value.toString().trimmed();
    const QUrl url(text);
    return url.isLocalFile() ? url.toLocalFile() : text;
}
}

BbtkMapSync::BbtkMapSync(DocumentManager *documents, QObject *parent)
    : QObject(parent), m_documents(documents)
{
    QSettings saved;
    const auto configuration=QJsonDocument::fromJson(saved.value(QStringLiteral("bbtkMapSyncJson")).toString().toUtf8()).object().toVariantMap();
    configureReadOnlyRoots(configuration);
    configureAutomaticBuild(configuration);
    m_saveDebounce.setSingleShot(true);
    m_saveDebounce.setInterval(600);
    connect(&m_saveDebounce,&QTimer::timeout,this,&BbtkMapSync::startPendingBuild);
    if (m_documents) connect(m_documents,&DocumentManager::currentChanged,this,&BbtkMapSync::watchCurrentMap);
    watchCurrentMap();
    connect(&m_process,&QProcess::readyReadStandardOutput,this,&BbtkMapSync::readOutput);
    connect(&m_process,&QProcess::readyReadStandardError,this,&BbtkMapSync::readOutput);
    connect(&m_process,&QProcess::stateChanged,this,[this] { emit busyChanged(); });
    connect(&m_process,&QProcess::errorOccurred,this,[this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) setStatus(QStringLiteral("Could not start Python: ") + m_process.errorString());
    });
    connect(&m_process,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,
        [this](int code,QProcess::ExitStatus exit) {
        readOutput();
        if (m_cancelled) {
            setStatus((m_command.endsWith(QLatin1String("runtime")) || m_command == QLatin1String("activate-build"))
                ? QStringLiteral("Cancelled local update. Use Recover interrupted update before reopening the test game.")
                : QStringLiteral("Cancelled. Incomplete candidates are not usable.")); return;
        }
        if (exit != QProcess::NormalExit || code != 0) {
            const QString analysis=QDir(m_outputRoot).filePath(QStringLiteral("analysis/changes.json"));
            if (QFileInfo(analysis).isFile()) { m_report=analysis; emit reportChanged(); }
            setStatus((m_command.endsWith(QLatin1String("runtime")) || m_command == QLatin1String("activate-build"))
                ? QStringLiteral("BLOCKED. Review diagnostics and use Recover interrupted update if needed. Original map/online game unchanged.")
                : QStringLiteral("BLOCKED. Review the diagnostic output; runtime was not changed.")); return;
        }
        const auto lines = m_output.trimmed().split('\n');
        const auto result = QJsonDocument::fromJson(lines.isEmpty() ? QByteArray() : lines.last()).object();
        if (result.isEmpty()) { setStatus(QStringLiteral("BLOCKED: missing structured result.")); return; }
        m_report = result.value(QStringLiteral("report")).toString();
        emit reportChanged();
        if (result.value(QStringLiteral("status")).toString() == QLatin1String("BLOCKED")) {
            setStatus(QStringLiteral("BLOCKED: analysis found unsafe changes. Open the change report; runtime was not changed."));
            return;
        }
        if (m_command == QLatin1String("build-test")) {
            if (result.value(QStringLiteral("status")).toString() != QLatin1String("PASS")
                || !result.value(QStringLiteral("runtimeReady")).toBool()
                || !result.value(QStringLiteral("stagedRuntimeWritten")).toBool()
                || result.value(QStringLiteral("runtimeWritten")).toBool()) {
                setStatus(QStringLiteral("BLOCKED: Build Test did not return a verified isolated runtime.")); return;
            }
            m_lastBuild = m_outputRoot;
            emit reportChanged();
            setStatus(QStringLiteral("Build Test passed. Separate candidate only; active game and original map unchanged."));
            if (m_jobConfiguration.value(QStringLiteral("autoActivate")).toBool()) {
                const auto configuration = m_jobConfiguration;
                const auto generation = m_generation;
                QTimer::singleShot(0,this,[this,configuration,generation] {
                    auto *map = m_documents ? m_documents->current() : nullptr;
                    if (generation != m_generation || m_cancelled || m_pendingMap || !map || map != m_buildMap
                        || map->isDirty() || map->isLoading() || QFileInfo(map->filePath()).canonicalFilePath() != m_buildPath) return;
                    start(QStringLiteral("activate-build"),configuration);
                });
            }
        } else if (m_command.endsWith(QLatin1String("runtime")) || m_command == QLatin1String("activate-build")) {
            if (result.value(QStringLiteral("status")).toString() != QLatin1String("PASS")
                || !result.value(QStringLiteral("managedTestRuntime")).toBool()
                || !result.value(QStringLiteral("originalSourceWritten")).isBool()
                || !result.value(QStringLiteral("originalGameWritten")).isBool()
                || result.value(QStringLiteral("originalSourceWritten")).toBool()
                || result.value(QStringLiteral("originalGameWritten")).toBool()) {
                setStatus(QStringLiteral("BLOCKED: invalid managed test runtime result.")); return;
            }
            m_testEntry = result.value(QStringLiteral("entry")).toString();
            m_runtimeRoot = m_outputRoot;
            emit reportChanged();
            setStatus(QStringLiteral("Local test runtime ready. Online game and original map unchanged; reopen the test page when ready."));
        } else {
            setStatus(m_command == QLatin1String("backup") ? QStringLiteral("Backup complete.")
                : QStringLiteral("Analysis complete. Runtime/overlay/save checks are still pending."));
        }
    });
    connect(&m_process,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,[this] {
        if (m_pendingMap) m_saveDebounce.start();
    });
}

void BbtkMapSync::configureAutomaticBuild(const QVariantMap &configuration)
{
    if (configuration == m_automaticConfiguration) return;
    m_saveDebounce.stop();
    m_pendingMap.clear(); m_pendingPath.clear();
    m_automaticConfiguration = configuration;
}

void BbtkMapSync::watchCurrentMap()
{
    ++m_checkSerial;
    if (m_saveCheck) m_saveCheck->kill();
    emit saveCheckReset();
    disconnect(m_saveConnection);
    auto *map=m_documents ? m_documents->current() : nullptr;
    if (!map) return;
    m_saveConnection=connect(map,&OtbmReader::activitySave,this,[this,map](bool automatic,bool success) {
        if (!automatic && success && m_documents && m_documents->current()==map)
            scheduleSaveCheck(map);
        if (automatic || !success || !m_automaticConfiguration.value(QStringLiteral("autoBuild")).toBool()
            || !m_documents || m_documents->current()!=map) return;
        m_pendingMap=map;
        m_pendingPath=QFileInfo(map->filePath()).canonicalFilePath();
        m_saveDebounce.start();
    });
}

// Opt-in via the trusted local launcher, never via an OTBM, project or downloaded settings.
void BbtkMapSync::scheduleSaveCheck(OtbmReader *map)
{
    const QString worker = qEnvironmentVariable("BBTK_SAVE_CHECK_SCRIPT");
    const QString python = qEnvironmentVariable("BBTK_SAVE_CHECK_PYTHON");
    if (worker.isEmpty()) return;
    const quint64 serial = ++m_checkSerial;
    if (m_saveCheck) m_saveCheck->kill();
    emit saveCheckReset();
    const QString path = QFileInfo(map->filePath()).canonicalFilePath();
    if (path.isEmpty() || !QFileInfo(worker).isAbsolute() || !QFileInfo(worker).isFile()
        || !QFileInfo(python).isAbsolute() || !QFileInfo(python).isFile()) {
        emit saveCheckFinished(tr("Không tìm thấy bộ kiểm tra hoặc bản đồ đã lưu."), {}, false, QStringLiteral("Missing checker or saved map."));
        return;
    }
    emit saveCheckStarted();
    QTimer::singleShot(600, this, [this, serial, path, worker, python] {
        if (serial != m_checkSerial) return;
        auto *job = new QProcess(this);
        m_saveCheck = job;
        job->setWorkingDirectory(QFileInfo(worker).absolutePath());
        connect(job, &QProcess::errorOccurred, this, [this, serial, job](QProcess::ProcessError e) {
            if (e != QProcess::FailedToStart) return;
            job->deleteLater();
            if (serial == m_checkSerial)
                emit saveCheckFinished(tr("Không chạy được bộ kiểm tra.") + job->errorString(), {}, false, job->errorString());
        });
        connect(job, qOverload<int,QProcess::ExitStatus>(&QProcess::finished), this,
                [this, serial, job](int code, QProcess::ExitStatus status) {
            job->deleteLater();
            if (serial != m_checkSerial) return;
            const auto result = QJsonDocument::fromJson(job->readAllStandardOutput()).object();
            const auto message = result.value(QStringLiteral("message")).toString();
            const auto issues = result.value(QStringLiteral("issues"));
            if (code || status != QProcess::NormalExit || message.isEmpty() || !issues.isArray()) {
                emit saveCheckFinished(tr("Kiểm tra chưa xong. ") +
                    QString::fromUtf8(job->readAllStandardError().right(350)), {}, false, QString());
                return;
            }
            emit saveCheckFinished(message, issues.toArray().toVariantList(),
                result.value(QStringLiteral("passed")).toBool() && issues.toArray().isEmpty(), result.value(QStringLiteral("messageEn")).toString());
        });
        QTimer::singleShot(300000, job, [job] { if (job->state()!=QProcess::NotRunning) job->kill(); });
        job->start(python, {QStringLiteral("-I"), QStringLiteral("-X"), QStringLiteral("utf8"), worker, path});
    });
}

void BbtkMapSync::startPendingBuild()
{
    if (busy()) return; // One latest save remains queued until the worker ends.
    auto map=m_pendingMap;
    m_pendingMap.clear();
    const QString path=m_pendingPath; m_pendingPath.clear();
    if (!map || !m_documents || m_documents->current()!=map || map->isDirty() || map->isLoading()
        || path.isEmpty() || QFileInfo(map->filePath()).canonicalFilePath()!=path) return;
    start(QStringLiteral("build-test"),m_automaticConfiguration);
}

void BbtkMapSync::readOutput()
{
    m_output += m_process.readAllStandardOutput();
    m_errors += m_process.readAllStandardError();
    // Bound GUI memory while preserving complete trailing JSON response.
    if (m_output.size() > 1024*1024) m_output = m_output.right(1024*1024);
    if (m_errors.size() > 1024*1024) m_errors = m_errors.right(1024*1024);
    emit logChanged();
}

void BbtkMapSync::setStatus(const QString &value)
{
    if (m_status == value) return;
    m_status = value;
    emit statusChanged();
}

bool BbtkMapSync::start(const QString &command,const QVariantMap &configuration)
{
    configureReadOnlyRoots(configuration);
    if (busy()) return false;
    const bool managed = command == QLatin1String("init-runtime") || command == QLatin1String("activate-build")
        || command == QLatin1String("rollback-runtime") || command == QLatin1String("recover-runtime")
        || command == QLatin1String("inspect-runtime");
    if (!managed && command != QLatin1String("backup") && command != QLatin1String("analyze") && command != QLatin1String("build-test")) {
        setStatus(QStringLiteral("Use Backup, Analyze or isolated Build Test. Active-runtime Sync is unavailable.")); return false;
    }
    QString policy = configuration.value(QStringLiteral("policy")).toString();
    if (policy.isEmpty()) policy = QStringLiteral("lossless-editor-save-v1");
    if (command == QLatin1String("build-test") && policy != QLatin1String("lossless-editor-save-v1")
        && policy != QLatin1String("monster-placement-v1") && policy != QLatin1String("ground-extension-v1")
        && policy != QLatin1String("ground-and-monsters-v1") && policy != QLatin1String("source-monsters-v1") && policy != QLatin1String("studio-actors-v2") && policy != QLatin1String("studio-world-v3")) {
        setStatus(QStringLiteral("Unknown Build Test import policy; no process started.")); return false;
    }
    auto *map = m_documents ? m_documents->current() : nullptr;
    if (!map || map->isLoading() || map->isDirty() || !QFileInfo(map->filePath()).isFile()) {
        setStatus(QStringLiteral("Save the current editable map first, then retry.")); return false;
    }
    const QString repositoryText = localPath(configuration.value(QStringLiteral("repository")));
    const QString sourceText = localPath(configuration.value(QStringLiteral("source")));
    if (repositoryText.isEmpty() || sourceText.isEmpty()) {
        setStatus(QStringLiteral("Choose the repository and original source first.")); return false;
    }
    const QString repository = QDir(repositoryText).canonicalPath();
    const QString source = QDir(sourceText).canonicalPath();
    const QString backups = localPath(configuration.value(QStringLiteral("backups")));
    const QString analysis = localPath(configuration.value(QStringLiteral("analysis")));
    const QString script = QDir(repository).filePath(QStringLiteral("tools/map-sync.py"));
    if (repository.isEmpty() || source.isEmpty() || backups.isEmpty()
        || !QFileInfo(QDir(source).filePath(QStringLiteral("data/items/items.otb"))).isFile()
        || !QFileInfo(script).isFile() || (command != QLatin1String("backup") && analysis.isEmpty())) {
        setStatus(QStringLiteral("Choose the BBTK repository, original source and separate backup/analysis folders.")); return false;
    }
    QStringList arguments{script,command};
    if (managed) {
        const QString runtime = localPath(configuration.value(QStringLiteral("runtime")));
        if (runtime.isEmpty()) { setStatus(QStringLiteral("Choose a separate managed LOCAL test folder first.")); return false; }
        m_outputRoot = runtime;
        arguments << QStringLiteral("--runtime-root") << runtime;
        if (command == QLatin1String("init-runtime")) {
            QString baseline = localPath(configuration.value(QStringLiteral("baseline")));
            if (baseline.isEmpty()) baseline = QDir(source).filePath(QStringLiteral("data/world/poke.otbm"));
            arguments << QStringLiteral("--original-source") << source
                << QStringLiteral("--protect") << repository
                << QStringLiteral("--protect") << QFileInfo(map->filePath()).absolutePath()
                << QStringLiteral("--protect") << QFileInfo(baseline).absolutePath();
        } else if (command == QLatin1String("activate-build")) {
            if (m_lastBuild.isEmpty()) { setStatus(QStringLiteral("Run a successful Build Test in this session first.")); return false; }
            arguments << m_lastBuild << QStringLiteral("--map") << map->filePath();
        }
    } else if (command == QLatin1String("backup")) {
        arguments << map->filePath() << QStringLiteral("--directory") << backups
            << QStringLiteral("--original-source") << source;
    } else {
        QString baseline = localPath(configuration.value(QStringLiteral("baseline")));
        if (baseline.isEmpty()) baseline = QDir(source).filePath(QStringLiteral("data/world/poke.otbm"));
        if (!QFileInfo(baseline).isFile()) { setStatus(QStringLiteral("The baseline OTBM was not found.")); return false; }
        m_outputRoot = QDir(analysis).filePath(command + QLatin1Char('-') + QUuid::createUuid().toString(QUuid::WithoutBraces));
        arguments << QStringLiteral("--map") << map->filePath() << QStringLiteral("--baseline") << baseline
            << QStringLiteral("--output-directory") << m_outputRoot
            << QStringLiteral("--backup-directory") << backups << QStringLiteral("--original-source") << source;
    }
    if (command == QLatin1String("build-test")) arguments << QStringLiteral("--policy") << policy;
    m_jobConfiguration = configuration;
    if (command == QLatin1String("build-test")) {
        m_buildMap = map;
        m_buildPath = QFileInfo(map->filePath()).canonicalFilePath();
    }
    m_output.clear(); m_errors.clear(); m_report.clear(); m_cancelled = false; m_command = command;
    ++m_generation;
    emit logChanged(); emit reportChanged();
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("PYTHONUTF8"),QStringLiteral("1"));
    m_process.setProcessEnvironment(environment);
    m_process.setWorkingDirectory(repository);
    QString program = localPath(configuration.value(QStringLiteral("python")));
    if (program.isEmpty()) program = QStringLiteral("python");
    setStatus(QStringLiteral("Running local ") + command + QStringLiteral("…"));
    m_process.start(program,arguments);
    return true;
}

void BbtkMapSync::cancel()
{
    m_saveDebounce.stop(); m_pendingMap.clear(); m_pendingPath.clear();
    m_cancelled = true;
    if (!busy()) return;
    const auto generation = m_generation;
    m_process.terminate();
    QTimer::singleShot(3000,this,[this,generation] { if (generation == m_generation && busy()) m_process.kill(); });
}

bool BbtkMapSync::openReport() const
{
    const QString file = QFileInfo(m_report).canonicalFilePath();
    if (file.isEmpty() || QFileInfo(file).suffix() != QLatin1String("json")) return false;
    const QString root = QFileInfo(m_outputRoot).canonicalFilePath();
    if (root.isEmpty()) return false;
    const QString relative = QDir(root).relativeFilePath(file);
    if (relative == QLatin1String("..") || relative.startsWith(QStringLiteral("../")) || QDir::isAbsolutePath(relative)) return false;
    return QDesktopServices::openUrl(QUrl::fromLocalFile(file));
}

bool BbtkMapSync::saveEditableMap(const QVariantMap &configuration)
{
    configureReadOnlyRoots(configuration);
    if (busy()) return false;
    auto *map = m_documents ? m_documents->current() : nullptr;
    const QString sourceText = localPath(configuration.value(QStringLiteral("source")));
    const QString source = sourceText.isEmpty() ? QString() : QDir(sourceText).canonicalPath();
    const QString file = map ? QFileInfo(map->filePath()).canonicalFilePath() : QString();
    if (!map || source.isEmpty() || file.isEmpty() || map->isLoading()
        || !QFileInfo(QDir(source).filePath(QStringLiteral("data/items/items.otb"))).isFile()) {
        setStatus(QStringLiteral("Configure Original Source and open a saved editable-world copy first.")); return false;
    }
    const QString relative = QDir(source).relativeFilePath(file);
    if (!QDir::isAbsolutePath(relative) && relative != QLatin1String("..") && !relative.startsWith(QStringLiteral("../"))) {
        setStatus(QStringLiteral("Original Source is read-only. Open a separate editable map copy.")); return false;
    }
    const QString baselineText = localPath(configuration.value(QStringLiteral("baseline")));
    const QString baseline = baselineText.isEmpty() ? QString() : QFileInfo(baselineText).canonicalFilePath();
    if (!baseline.isEmpty() && file == baseline) {
        setStatus(QStringLiteral("The baseline map is read-only, even outside Original Source. Open a separate editable copy."));
        return false;
    }
    if (!map->saveFile(map->filePath())) { setStatus(map->errorString()); return false; }
    setStatus(QStringLiteral("Editable map saved. No Sync/Build/Deploy was started."));
    return true;
}

bool BbtkMapSync::configureReadOnlyRoots(const QVariantMap &configuration)
{
    const QString sourceText=localPath(configuration.value(QStringLiteral("source")));
    const QString source=sourceText.isEmpty() ? QString() : QDir(sourceText).canonicalPath();
    const bool sourceValid=!source.isEmpty() && QFileInfo(QDir(source).filePath(QStringLiteral("data/items/items.otb"))).isFile();
    if (sourceValid) m_protectedSource=source;
    QStringList directories;
    if (!m_protectedSource.isEmpty()) directories.append(m_protectedSource);
    const QString baseline=localPath(configuration.value(QStringLiteral("baseline")));
    if (baseline.isEmpty()) m_protectedBaseline.clear();
    else if (QFileInfo(baseline).isFile()) m_protectedBaseline=QFileInfo(baseline).absolutePath();
    if (!m_protectedBaseline.isEmpty()) directories.append(m_protectedBaseline);
    // Partially typed/temporarily unavailable paths must not remove an already
    // configured source guard. Baseline protection also works without source.
    if (!directories.isEmpty()) OtbmReader::setProtectedWriteDirectories(directories);
    return sourceValid;
}


QString BbtkMapSync::testGamePath() const
{
    if (busy() || m_testEntry.isEmpty() || !QFileInfo(m_testEntry).isFile()) return {};
    const QString root = QFileInfo(m_runtimeRoot).canonicalFilePath();
    const QString entry = QFileInfo(m_testEntry).canonicalFilePath();
    if (root.isEmpty() || entry != QDir(root).filePath(QStringLiteral("game/index.html"))) return {};
    const QString alias = localPath(m_automaticConfiguration.value(QStringLiteral("testEntryAlias")));
    if (alias.isEmpty()) return entry;
    // Preserve the browser's existing file URL when physical data moves drives.
    // Only an alias resolving to this exact verified game entry may be opened.
    return QFileInfo(alias).canonicalFilePath() == entry ? alias : QString();
}

bool BbtkMapSync::openTestGame() const
{
    const QString entry = testGamePath();
    return !entry.isEmpty() && QDesktopServices::openUrl(QUrl::fromLocalFile(entry));
}
