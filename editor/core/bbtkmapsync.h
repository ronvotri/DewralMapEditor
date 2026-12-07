#pragma once
#include <QObject>
#include <QProcess>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
class DocumentManager;

// Local analysis / isolated candidate builds. No deployment or active-runtime writes.
class BbtkMapSync : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QString log READ log NOTIFY logChanged)
    Q_PROPERTY(QString reportPath READ reportPath NOTIFY reportChanged)
public:
    explicit BbtkMapSync(DocumentManager *documents, QObject *parent = nullptr);
    bool busy() const { return m_process.state() != QProcess::NotRunning; }
    QString status() const { return m_status; }
    QString log() const { return QString::fromUtf8(m_output) + QString::fromUtf8(m_errors); }
    QString reportPath() const { return m_report; }
    Q_INVOKABLE bool start(const QString &command, const QVariantMap &configuration);
    Q_INVOKABLE void cancel();
    Q_INVOKABLE bool saveEditableMap(const QVariantMap &configuration);
    Q_INVOKABLE bool openReport() const;
    Q_INVOKABLE bool configureReadOnlyRoots(const QVariantMap &configuration);
signals:
    void busyChanged();
    void statusChanged();
    void logChanged();
    void reportChanged();
private:
    void readOutput();
    void setStatus(const QString &value);
    DocumentManager *m_documents;
    QProcess m_process;
    QByteArray m_output, m_errors;
    QString m_status, m_report, m_outputRoot, m_command;
    QString m_protectedSource, m_protectedBaseline;
    bool m_cancelled = false;
    quint64 m_generation = 0;
};
