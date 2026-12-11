#pragma once
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QVariantMap>
#include <QJsonArray>
#include <QUrl>
#include <QTemporaryDir>
#include <memory>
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
    Q_PROPERTY(bool hasPackage READ hasPackage NOTIFY changed)
    Q_PROPERTY(QUrl previewUrl READ previewUrl NOTIFY changed)
    Q_PROPERTY(QVariantList previewRect READ previewRect NOTIFY changed)
    Q_PROPERTY(int previewFloor READ previewFloor NOTIFY changed)
    Q_PROPERTY(QVariantList previewTowns READ previewTowns NOTIFY changed)
    Q_PROPERTY(QVariantList previewBounds READ previewBounds NOTIFY changed)
    Q_PROPERTY(QString previewInfo READ previewInfo NOTIFY changed)
public:
    explicit BbtkRegionScan(QObject *parent = nullptr);
    ~BbtkRegionScan() override;
    bool busy() const { return m_busy; }
    QString status() const { return m_status; }
    QString summary() const { return m_summary; }
    bool hasReport() const { return !m_report.isEmpty() && !m_packageReady; }
    bool hasPackage() const { return !m_report.isEmpty() && m_packageReady; }
    QUrl previewUrl() const { return m_previewUrl; }
    QVariantList previewRect() const { return m_previewRect; }
    int previewFloor() const { return m_previewFloor; }
    QVariantList previewTowns() const { return m_previewTowns; }
    QVariantList previewBounds() const { return m_previewBounds; }
    QString previewInfo() const { return m_previewInfo; }
    Q_INVOKABLE bool start(const QVariantMap &configuration);
    Q_INVOKABLE bool startPreview(const QVariantMap &configuration);
    Q_INVOKABLE bool startPackage(const QVariantMap &configuration);
    Q_INVOKABLE bool copyPackage() const;
    Q_INVOKABLE void clearPreview();
    Q_INVOKABLE void cancel();
    Q_INVOKABLE bool copyReport() const;
    Q_INVOKABLE void clearReport();
signals:
    void changed();
private:
    enum class Mode { Scan, Preview, Package };
    bool startJob(const QVariantMap &configuration, Mode mode);
    bool acceptPackage(const QJsonObject &obj);
    bool copyResult() const;
    bool acceptPreview(const QJsonObject &obj);
    void resetPreview();
    void readOutput();
    void finish(int code, QProcess::ExitStatus exit);
    bool reject(const QString &message);
    QProcess m_process;
    QTimer m_timeout;
    QByteArray m_stdout, m_stderr, m_report;
    QString m_status, m_summary, m_stopReason, m_mapName;
    QJsonArray m_rect, m_floors;
    bool m_busy = false;
    Mode m_mode = Mode::Scan;
    bool m_packageReady = false;
    std::unique_ptr<QTemporaryDir> m_previewDir;
    QUrl m_previewUrl;
    QVariantList m_previewRect, m_previewTowns, m_previewBounds;
    int m_previewFloor = -1;
    QString m_previewInfo;
    quint64 m_previewGeneration = 0;
};
