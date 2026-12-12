#pragma once
#include <QObject>
#include <QProcess>
#include <QVariantMap>
#include <QPointer>
#include <QTimer>
#include <QtQml/qqmlregistration.h>
class DocumentManager;
class OtbmReader;

// Local analysis, isolated builds and an explicitly managed local test runtime. No deployment.
class BbtkMapSync : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QString log READ log NOTIFY logChanged)
    Q_PROPERTY(QString lastBuild READ lastBuild NOTIFY reportChanged)
    Q_PROPERTY(QString testEntry READ testEntry NOTIFY reportChanged)
    Q_PROPERTY(QString reportPath READ reportPath NOTIFY reportChanged)
public:
    explicit BbtkMapSync(DocumentManager *documents, QObject *parent = nullptr);
    bool busy() const { return m_process.state() != QProcess::NotRunning; }
    QString status() const { return m_status; }
    QString log() const { return QString::fromUtf8(m_output) + QString::fromUtf8(m_errors); }
    QString lastBuild() const { return m_lastBuild; }
    QString testEntry() const { return m_testEntry; }
    QString reportPath() const { return m_report; }
    Q_INVOKABLE bool start(const QString &command, const QVariantMap &configuration);
    Q_INVOKABLE void cancel();
    Q_INVOKABLE bool saveEditableMap(const QVariantMap &configuration);
    Q_INVOKABLE bool openReport() const;
    Q_INVOKABLE bool openTestGame() const;
    QString testGamePath() const;
    Q_INVOKABLE bool configureReadOnlyRoots(const QVariantMap &configuration);
    Q_INVOKABLE void configureAutomaticBuild(const QVariantMap &configuration);
signals:
    void saveCheckReset();
    void saveCheckStarted();
    void saveCheckFinished(const QString &message, const QVariantList &issues, bool passed, const QString &english);
    void busyChanged();
    void statusChanged();
    void logChanged();
    void reportChanged();
private:
    void scheduleSaveCheck(OtbmReader *map);
    QPointer<QProcess> m_saveCheck;
    quint64 m_checkSerial = 0;
    void readOutput();
    void setStatus(const QString &value);
    void watchCurrentMap();
    void startPendingBuild();
    DocumentManager *m_documents;
    QProcess m_process;
    QByteArray m_output, m_errors;
    QString m_status, m_report, m_outputRoot, m_command;
    QString m_protectedSource, m_protectedBaseline;
    bool m_cancelled = false;
    quint64 m_generation = 0;
    QVariantMap m_automaticConfiguration, m_jobConfiguration;
    QString m_lastBuild, m_testEntry, m_runtimeRoot, m_buildPath;
    QPointer<OtbmReader> m_buildMap;
    QMetaObject::Connection m_saveConnection;
    QPointer<OtbmReader> m_pendingMap;
    QString m_pendingPath;
    QTimer m_saveDebounce;
};
