#pragma once
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QVariantMap>
#include <QJsonArray>
#include <QJsonObject>
#include <QStringList>
#include <QUrl>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <memory>
#include <QtQml/qqmlregistration.h>

// Isolated scanner and scratch candidate writer. Does not own or change any map reader, client
// profile, document, build configuration or asset registry.
class BbtkRegionScan : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString summary READ summary NOTIFY changed)
    Q_PROPERTY(bool hasReport READ hasReport NOTIFY changed)
    Q_PROPERTY(bool hasPackage READ hasPackage NOTIFY changed)
    Q_PROPERTY(bool hasPlan READ hasPlan NOTIFY changed)
    Q_PROPERTY(bool hasQuestReport READ hasQuestReport NOTIFY changed)
    Q_PROPERTY(bool hasZoneReport READ hasZoneReport NOTIFY changed)
    Q_PROPERTY(QVariantMap zoneCounts READ zoneCounts NOTIFY changed)
    Q_PROPERTY(bool hasZoneArtifact READ hasZoneArtifact NOTIFY changed)
    Q_PROPERTY(bool zoneArtifactIsLibrary READ zoneArtifactIsLibrary NOTIFY changed)
    Q_PROPERTY(QString zoneArtifactSha READ zoneArtifactSha NOTIFY changed)
    Q_PROPERTY(QVariantList zoneLibraryRows READ zoneLibraryRows NOTIFY changed)
    Q_PROPERTY(bool canStageZone READ canStageZone NOTIFY changed)
    Q_PROPERTY(bool canRestoreZone READ canRestoreZone NOTIFY changed)
    Q_PROPERTY(QString zoneCandidateMap READ zoneCandidateMap NOTIFY changed)
    Q_PROPERTY(QString zoneRestoredMap READ zoneRestoredMap NOTIFY changed)
    Q_PROPERTY(bool hasBuilderChoices READ hasBuilderChoices NOTIFY changed)
    Q_PROPERTY(bool hasBuilderReview READ hasBuilderReview NOTIFY changed)
    Q_PROPERTY(bool hasBuilderCandidate READ hasBuilderCandidate NOTIFY changed)
    Q_PROPERTY(QString builderCandidateSha READ builderCandidateSha NOTIFY changed)
    Q_PROPERTY(QVariantMap builderChoices READ builderChoices NOTIFY changed)
    Q_PROPERTY(QString builderReviewText READ builderReviewText NOTIFY changed)
    Q_PROPERTY(int questReferenceCount READ questReferenceCount NOTIFY changed)
    Q_PROPERTY(bool hasAssetPlan READ hasAssetPlan NOTIFY changed)
    Q_PROPERTY(bool canStageAssets READ canStageAssets NOTIFY changed)
    Q_PROPERTY(QString candidateProfile READ candidateProfile NOTIFY changed)
    Q_PROPERTY(bool canStageGeometry READ canStageGeometry NOTIFY changed)
    Q_PROPERTY(bool canRestoreGeometry READ canRestoreGeometry NOTIFY changed)
    Q_PROPERTY(QString candidateMap READ candidateMap NOTIFY changed)
    Q_PROPERTY(QString restoredMap READ restoredMap NOTIFY changed)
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
    bool hasReport() const { return !m_report.isEmpty(); }
    bool hasPackage() const { return !m_package.isEmpty(); }
    bool hasPlan() const { return hasReport() && m_mode == Mode::Plan; }
    bool hasQuestReport() const { return hasReport() && m_mode == Mode::QuestReference; }
    bool hasZoneReport() const { return !busy() && hasReport() && m_mode == Mode::ZoneReview && !m_zoneReport.isEmpty(); }
    QVariantMap zoneCounts() const { return hasZoneReport() ? m_zoneReport.value("counts").toObject().toVariantMap() : QVariantMap{}; }
    bool hasZoneArtifact() const { return !busy() && !m_zoneArtifact.isEmpty(); }
    bool zoneArtifactIsLibrary() const { return hasZoneArtifact() && m_mode==Mode::ZoneLibrary; }
    QString zoneArtifactSha() const { return hasZoneArtifact()?m_zoneArtifactSha:QString{}; }
    QVariantList zoneLibraryRows() const { return zoneArtifactIsLibrary()?m_zoneArtifactRows.toVariantList():QVariantList{}; }
    bool canStageZone() const;
    bool canRestoreZone() const { return !busy() && !m_zoneReceipt.isEmpty() && !m_zoneCandidateMap.isEmpty(); }
    QString zoneCandidateMap() const { return m_zoneCandidateMap; }
    QString zoneRestoredMap() const { return m_zoneRestoredMap; }
    bool hasBuilderChoices() const { return !m_builderChoices.isEmpty(); }
    bool hasBuilderReview() const { return hasReport() && m_mode == Mode::BuilderReview && !m_builderReviewed.isEmpty(); }
    bool hasBuilderCandidate() const { return m_mode == Mode::BuilderExport && !m_builderCandidate.isEmpty() && !busy(); }
    QString builderCandidateSha() const { return hasBuilderCandidate() ? m_builderCandidateSha : QString{}; }
    QVariantMap builderChoices() const { return m_builderChoices.toVariantMap(); }
    QString builderReviewText() const { return hasBuilderReview() ? m_builderDetail : QString{}; }
    int questReferenceCount() const { return hasQuestReport() ? int(m_questRows.size()) : 0; }
    bool hasAssetPlan() const { return hasReport() && m_mode == Mode::AssetPlan; }
    bool canStageAssets() const { return !busy() && hasAssetPlan() && m_assetPlan.value("newItems").toInt()>0; }
    QString candidateProfile() const { return m_candidateProfile; }
    bool canStageGeometry() const;
    bool canRestoreGeometry() const { return !busy() && !m_geometryReceipt.isEmpty() && !m_candidateMap.isEmpty(); }
    QString candidateMap() const { return m_candidateMap; }
    QString restoredMap() const { return m_restoredMap; }
    QUrl previewUrl() const { return m_previewUrl; }
    QVariantList previewRect() const { return m_previewRect; }
    int previewFloor() const { return m_previewFloor; }
    QVariantList previewTowns() const { return m_previewTowns; }
    QVariantList previewBounds() const { return m_previewBounds; }
    QString previewInfo() const { return m_previewInfo; }
    Q_INVOKABLE bool start(const QVariantMap &configuration);
    Q_INVOKABLE bool startPreview(const QVariantMap &configuration);
    Q_INVOKABLE bool startPackage(const QVariantMap &configuration);
    Q_INVOKABLE bool startPlan(const QVariantMap &configuration);
    Q_INVOKABLE bool startQuestReference(const QVariantMap &configuration);
    Q_INVOKABLE bool startZoneReview(const QVariantMap &configuration);
    Q_INVOKABLE bool currentZoneReport(const QVariantMap &configuration) const;
    Q_INVOKABLE QVariantList zoneRuns(int floor) const;
    Q_INVOKABLE bool copyZoneReview(const QVariantMap &configuration) const;
    Q_INVOKABLE bool stageZone(const QVariantMap &configuration, const QString &scratchRoot, bool confirmed);
    Q_INVOKABLE bool restoreZone(bool confirmed);
    Q_INVOKABLE bool startZoneLibraryJob(const QVariantMap &configuration, const QString &action,
        const QString &library, const QString &expectedSha, const QString &removeKey, bool confirmed);
    Q_INVOKABLE QString saveZoneArtifact(const QString &folder) const;
    Q_INVOKABLE bool startBuilderChoices(const QVariantMap &configuration);
    Q_INVOKABLE bool startBuilderReview(const QVariantMap &configuration, const QString &draftJson);
    Q_INVOKABLE bool currentBuilderDraft(const QString &draftJson) const;
    Q_INVOKABLE bool startBuilderExport(const QVariantMap &configuration, const QString &draftJson, bool confirmed);
    Q_INVOKABLE bool currentBuilderCandidate(const QString &draftJson) const;
    Q_INVOKABLE bool copyBuilderCandidate(const QString &draftJson) const;
    Q_INVOKABLE QString saveBuilderCandidate(const QString &draftJson, const QString &folder) const;
    Q_INVOKABLE bool copyBuilderDraft(const QString &draftJson) const;
    Q_INVOKABLE QVariantList findQuestReferences(const QString &query, const QString &kind) const;
    Q_INVOKABLE QString questDetail(const QString &id) const;
    Q_INVOKABLE bool copyQuestPosition(const QString &id, bool destination) const;
    Q_INVOKABLE bool startAssetPlan(const QVariantMap &configuration);
    Q_INVOKABLE bool stageAssets(const QVariantMap &configuration);
    Q_INVOKABLE bool stageGeometry(const QVariantMap &configuration);
    Q_INVOKABLE bool restoreGeometry(bool confirmed);
    Q_INVOKABLE void clearPlan();
    Q_INVOKABLE bool copyPackage() const;
    Q_INVOKABLE void clearPreview();
    Q_INVOKABLE void cancel();
    Q_INVOKABLE bool copyReport() const;
    Q_INVOKABLE void clearReport();
signals:
    void changed();
private:
    enum class Mode { Scan, Preview, Package, Plan, AssetPlan, AssetStage, GeometryStage, GeometryRestore, QuestReference, BuilderChoices, BuilderReview, BuilderExport, ZoneReview, ZoneStage, ZoneRestore, ZoneLibrary, ZoneExport };
    void resetZone();
    bool acceptZoneReview(const QJsonObject &obj);
    bool acceptZoneStage(const QJsonObject &obj);
    bool acceptZoneRestore(const QJsonObject &obj);
    bool acceptZoneArtifact(const QJsonObject &obj);
    void resetBuilder();
    bool startBuilderJob(const QVariantMap &configuration, const QString &draftJson, bool review);
    bool acceptBuilderChoices(const QJsonObject &obj);
    bool acceptBuilderReview(const QJsonObject &obj);
    bool acceptBuilderExport(const QJsonObject &obj);
    bool matchesBuilderDraft(const QString &draftJson) const;
    void resetBuilderCandidate();
    bool acceptQuestReference(const QJsonObject &obj);
    QJsonObject questRow(const QString &id) const;
    void resetGeometryResult();
    bool acceptGeometryStage(const QJsonObject &obj);
    bool acceptGeometryRestore(const QJsonObject &obj);
    bool launch(const QString &repo, const QString &python, const QStringList &args, const QString &status);
    void resetAssetResult();
    bool acceptAssetPlan(const QJsonObject &obj);
    bool acceptAssetStage(const QJsonObject &obj);
    bool startJob(const QVariantMap &configuration, Mode mode);
    bool acceptPackage(const QJsonObject &obj);
    bool acceptPlan(const QJsonObject &obj);
    bool copyResult(const QByteArray &bytes) const;
    bool acceptPreview(const QJsonObject &obj);
    void resetPreview();
    void readOutput();
    void finish(int code, QProcess::ExitStatus exit);
    bool reject(const QString &message);
    QProcess m_process;
    QTimer m_timeout;
    QByteArray m_stdout, m_stderr, m_report, m_package;
    QString m_packageSummary, m_packageSha, m_targetName;
    QJsonArray m_planAnchor, m_planRect, m_planFloors;
    QJsonObject m_assetPlan;
    QJsonObject m_zoneReport, m_zoneRequest;
    QString m_zoneKind, m_zoneOperation, m_zoneKey;
    QStringList m_zoneInputs;
    QJsonObject m_zoneReceipt;
    QString m_zoneScratch,m_zoneDirectory,m_zoneCandidateMap,m_zoneRestoredMap;
    QByteArray m_zoneArtifact;
    QString m_zoneArtifactSha,m_zoneArtifactAction;
    QStringList m_zoneArtifactInputs;
    QJsonObject m_zoneArtifactPrevious,m_zoneArtifactSource;
    QJsonArray m_zoneArtifactExpectedRows,m_zoneArtifactRows;
    QJsonObject m_builderChoices, m_builderSubmitted, m_builderReviewed;
    QStringList m_builderInputs;
    QString m_builderDetail;
    QJsonObject m_builderExportReview;
    QByteArray m_builderCandidate;
    QString m_builderCandidateSha;
    QJsonArray m_questRows;
    QStringList m_questSearch;
    QStringList m_assetInputs;
    QString m_assetScratch, m_candidateProfile;
    QJsonObject m_geometryPlan, m_geometryReceipt;
    QStringList m_geometryInputs;
    QString m_geometryScratch, m_geometryDirectory, m_candidateMap, m_restoredMap;
    bool m_geometryAllowRemap = false;
    std::unique_ptr<QTemporaryFile> m_planInput;
    QString m_status, m_summary, m_stopReason, m_mapName;
    QJsonArray m_rect, m_floors;
    bool m_busy = false;
    Mode m_mode = Mode::Scan;

    std::unique_ptr<QTemporaryDir> m_previewDir;
    QUrl m_previewUrl;
    QVariantList m_previewRect, m_previewTowns, m_previewBounds;
    int m_previewFloor = -1;
    QString m_previewInfo;
    quint64 m_previewGeneration = 0;
};
