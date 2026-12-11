#pragma once
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QVariantMap>
#include <QJsonArray>
#include <QtQml/qqmlregistration.h>

// Isolated, read-only scanner. Does not own or change any map reader, client
// profile, document, build configuration or asset registry.
class BbtkRegionScan : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString summary READ summary NOTIFY changed)
    Q_PROPERTY(bool hasReport READ hasReport NOTIFY changed)
public:
    explicit BbtkRegionScan(QObject *parent = nullptr);
    ~BbtkRegionScan() override;
    bool busy() const { return m_busy; }
    QString status() const { return m_status; }
    QString summary() const { return m_summary; }
    bool hasReport() const { return !m_report.isEmpty(); }
    Q_INVOKABLE bool start(const QVariantMap &configuration);
    Q_INVOKABLE void cancel();
    Q_INVOKABLE bool copyReport() const;
    Q_INVOKABLE void clearReport();
signals:
    void changed();
private:
    void readOutput();
    void finish(int code, QProcess::ExitStatus exit);
    bool reject(const QString &message);
    QProcess m_process;
    QTimer m_timeout;
    QByteArray m_stdout, m_stderr, m_report;
    QString m_status, m_summary, m_stopReason, m_mapName;
    QJsonArray m_rect, m_floors;
    bool m_busy = false;
};
