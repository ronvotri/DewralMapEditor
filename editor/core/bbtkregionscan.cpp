#include "bbtkregionscan.h"
#include <QClipboard>
#include <QBuffer>
#include <QImageReader>
#include <QImage>
#include <QFile>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QSet>
#include <QMap>
#include <QCryptographicHash>
#include <QUrl>
#include <algorithm>
#include <cmath>

namespace {
constexpr qsizetype maxOutput = 16 * 1024 * 1024;
constexpr qsizetype maxError = 64 * 1024;
QString localPath(const QVariant &value)
{
    const QString text = value.toString().trimmed();
    const QUrl url(text);
    return url.isLocalFile() ? url.toLocalFile() : text;
}
QString inputFile(const QVariant &value, const QString &suffix)
{
    const QString path = localPath(value);
    if (path.isEmpty() || !QDir::isAbsolutePath(path)) return {};
    const QFileInfo info(path);
    if (!info.isFile() || info.suffix().compare(suffix, Qt::CaseInsensitive) != 0) return {};
    return info.canonicalFilePath();
}
bool number(const QVariant &value, int maximum, int &out)
{
    bool ok = false;
    const double n = value.toDouble(&ok);
    if (!ok || !std::isfinite(n) || n < 0 || n > maximum || std::floor(n) != n) return false;
    out = static_cast<int>(n);
    return true;
}
}

BbtkRegionScan::BbtkRegionScan(QObject *parent) : QObject(parent)
{
    m_timeout.setSingleShot(true);
    m_timeout.setInterval(10 * 60 * 1000);
    connect(&m_timeout, &QTimer::timeout, this, [this] {
        if (!m_busy) return;
        m_stopReason = QStringLiteral("Scan exceeded the 10-minute limit. No report accepted.");
        m_process.kill();
    });
    connect(&m_process, &QProcess::readyReadStandardOutput, this, &BbtkRegionScan::readOutput);
    connect(&m_process, &QProcess::readyReadStandardError, this, &BbtkRegionScan::readOutput);
    connect(&m_process, qOverload<int,QProcess::ExitStatus>(&QProcess::finished),
            this, &BbtkRegionScan::finish);
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart && m_busy) {
            m_stopReason = QStringLiteral("Could not start Python: ") + m_process.errorString();
            finish(-1, QProcess::CrashExit);
        }
    });
}
BbtkRegionScan::~BbtkRegionScan()
{
    m_timeout.stop();
    disconnect(&m_process, nullptr, this, nullptr);
    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
        m_process.waitForFinished(3000);
    }
}
bool BbtkRegionScan::reject(const QString &message)
{
    m_status = message;
    if (m_mode!=Mode::ZoneRestore) resetZone();
    else m_zoneRestoredMap.clear();
    if (m_mode == Mode::AssetStage || m_mode == Mode::GeometryStage || m_mode == Mode::GeometryRestore
        || m_mode == Mode::ZoneStage || m_mode == Mode::ZoneRestore)
        m_status += QStringLiteral(" Check the selected scratch directory for any completed candidate or interrupted staging folder. Never activate an unverified result.");
    resetAssetResult();
    m_builderSubmitted=QJsonObject{};
    m_builderReviewed=QJsonObject{};
    m_builderDetail.clear();
    resetBuilderCandidate();
    if (m_mode!=Mode::BuilderReview && m_mode!=Mode::BuilderExport) resetBuilder();
    m_questRows = QJsonArray{};
    m_questSearch.clear();
    if (m_mode != Mode::GeometryRestore) resetGeometryResult();
    if (m_mode != Mode::Plan && m_mode != Mode::AssetPlan && m_mode != Mode::AssetStage
        && m_mode != Mode::GeometryStage && m_mode != Mode::GeometryRestore
        && m_mode != Mode::QuestReference && m_mode != Mode::BuilderChoices && m_mode != Mode::BuilderReview && m_mode != Mode::BuilderExport) {
        m_package.clear();
        m_packageSummary.clear();
        m_packageSha.clear();
    }
    m_planInput.reset();
    m_report.clear();
    m_summary.clear();
    emit changed();
    return false;
}
void BbtkRegionScan::resetAssetResult()
{
    m_assetPlan = QJsonObject{};
    m_assetInputs.clear();
    m_assetScratch.clear();
    m_candidateProfile.clear();
}
void BbtkRegionScan::resetGeometryResult()
{
    m_geometryPlan=QJsonObject{};
    m_geometryReceipt=QJsonObject{};
    m_geometryInputs.clear();
    m_geometryScratch.clear();
    m_geometryDirectory.clear();
    m_candidateMap.clear();
    m_restoredMap.clear();
    m_geometryAllowRemap=false;
}
void BbtkRegionScan::resetBuilderCandidate()
{
    m_builderCandidate.clear();
    m_builderCandidateSha.clear();
    m_builderExportReview=QJsonObject{};
}
void BbtkRegionScan::resetBuilder()
{
    resetBuilderCandidate();
    m_builderChoices=QJsonObject{};
    m_builderSubmitted=QJsonObject{};
    m_builderReviewed=QJsonObject{};
    m_builderInputs.clear();
    m_builderDetail.clear();
}
void BbtkRegionScan::clearReport()
{
    if (busy()) return;
    resetZone();
    resetAssetResult();
    resetGeometryResult();
    resetBuilder();
    m_questRows=QJsonArray{};
    m_questSearch.clear();
    m_package.clear();
    m_packageSummary.clear();
    m_packageSha.clear();
    m_report.clear();
    m_summary.clear();
    m_status.clear();
    emit changed();
}

void BbtkRegionScan::clearPlan()
{
    if (busy() || (m_mode != Mode::Plan && m_mode != Mode::AssetPlan && m_mode != Mode::AssetStage
        && m_mode != Mode::GeometryStage && m_mode != Mode::GeometryRestore
        && m_mode != Mode::QuestReference && m_mode != Mode::BuilderChoices && m_mode != Mode::BuilderReview && m_mode != Mode::BuilderExport && m_mode != Mode::ZoneReview
        && m_mode != Mode::ZoneStage && m_mode != Mode::ZoneRestore)) return;
    resetZone();
    resetAssetResult();
    resetGeometryResult();
    resetBuilder();
    m_questRows=QJsonArray{};
    m_questSearch.clear();
    m_report.clear();
    m_summary = m_packageSummary;
    m_status = hasPackage() ? QStringLiteral("Smart Copy package retained — destination plan cleared.") : QString{};
    emit changed();
}
void BbtkRegionScan::resetPreview()
{
    if (m_previewUrl.isLocalFile()) QFile::remove(m_previewUrl.toLocalFile());
    m_previewUrl = QUrl{};
    m_previewRect.clear(); m_previewTowns.clear(); m_previewBounds.clear();
    m_previewFloor = -1;
    m_previewInfo.clear();
}
void BbtkRegionScan::clearPreview()
{
    if (busy()) return;
    resetPreview();
    emit changed();
}
bool BbtkRegionScan::start(const QVariantMap &c)
{
    return startJob(c, Mode::Scan);
}
bool BbtkRegionScan::startPreview(const QVariantMap &c)
{
    return startJob(c, Mode::Preview);
}
bool BbtkRegionScan::startPackage(const QVariantMap &c)
{
    return startJob(c, Mode::Package);
}
bool BbtkRegionScan::startPlan(const QVariantMap &c)
{
    return startJob(c, Mode::Plan);
}
bool BbtkRegionScan::startQuestReference(const QVariantMap &c)
{
    return startJob(c,Mode::QuestReference);
}
void BbtkRegionScan::resetZone()
{
    m_zoneReport=QJsonObject{};
    m_zoneRequest=QJsonObject{};
    m_zoneKind.clear();m_zoneOperation.clear();m_zoneKey.clear();
    m_zoneInputs.clear();m_zoneReceipt=QJsonObject{};
    m_zoneScratch.clear();m_zoneDirectory.clear();m_zoneCandidateMap.clear();m_zoneRestoredMap.clear();
    m_zoneArtifact.clear();m_zoneArtifactSha.clear();m_zoneArtifactAction.clear();m_zoneArtifactInputs.clear();
    m_zoneArtifactPrevious=QJsonObject{};m_zoneArtifactSource=QJsonObject{};
    m_zoneArtifactExpectedRows=QJsonArray{};m_zoneArtifactRows=QJsonArray{};
}

namespace {
bool zoneBrushArgument(const QJsonValue &value,const QJsonArray &rect,const QJsonArray &floors,QString &encoded)
{
    encoded.clear();
    if(value.isUndefined())return true;
    if(!value.isArray()||rect.size()!=4||floors.isEmpty())return false;
    const auto mask=value.toArray();
    if(mask.isEmpty())return true;
    if(mask.size()>512)return false;
    const int x0=rect[0].toInt(),y0=rect[1].toInt(),xEnd=rect[2].toInt(),yEnd=rect[3].toInt();
    int minX=65536,minY=65536,maxX=-1,maxY=-1,prevZ=-1,prevY=-1,prevEnd=-1,total=0;
    QSet<int> used;
    QStringList rows;
    for(const auto &v:mask){
        if(!v.isArray())return false;
        const auto r=v.toArray();
        int n[4];
        if(r.size()!=4)return false;
        for(int i=0;i<4;++i){
            const auto d=r[i].toDouble(-1);
            if(!r[i].isDouble()||!std::isfinite(d)||std::floor(d)!=d||d<0||d>(i?65535:15))return false;
            n[i]=int(d);
        }
        const int z=n[0],y=n[1],a=n[2],b=n[3];
        if(!floors.contains(QJsonValue(z))||y<y0||y>yEnd||a<x0||a>b||b>xEnd||
           z<prevZ||(z==prevZ&&(y<prevY||(y==prevY&&a<=prevEnd+1))))return false;
        minX=std::min(minX,a);minY=std::min(minY,y);maxX=std::max(maxX,b);maxY=std::max(maxY,y);
        used.insert(z);total+=b-a+1;prevZ=z;prevY=y;prevEnd=b;
        rows<<QString("%1,%2,%3,%4").arg(z).arg(y).arg(a).arg(b);
    }
    encoded=rows.join(';');
    return total>0&&total<=65536&&used.size()==floors.size()
        &&minX==x0&&minY==y0&&maxX==xEnd&&maxY==yEnd&&encoded.size()<=12000;
}
}
bool BbtkRegionScan::startZoneReview(const QVariantMap &c)
{
    if (busy()) return false;
    m_mode=Mode::ZoneReview;
    resetZone();resetAssetResult();resetGeometryResult();resetBuilder();
    m_questRows=QJsonArray{};m_questSearch.clear();
    m_package.clear();m_packageSummary.clear();m_packageSha.clear();
    m_report.clear();m_summary.clear();m_planInput.reset();
    const auto repoText=localPath(c.value("repository"));
    const auto repo=QDir::isAbsolutePath(repoText)?QDir(repoText).canonicalPath():QString{};
    const auto script=repo.isEmpty()?QString{}:inputFile(QDir(repo).filePath("tools/zone-editor.py"),"py");
    const auto map=inputFile(c.value("targetMap"),"otbm");
    if (repo.isEmpty() || script.isEmpty() || !QDir(repo).relativeFilePath(script).startsWith("tools/") || map.isEmpty())
        return reject(QStringLiteral("Choose the trusted BBTK checkout with Zone Editor and an existing saved target OTBM."));
    const auto rect=c.value("rect").toList(),floors=c.value("floors").toList();
    int r[4];
    if (rect.size()!=4 || floors.isEmpty() || floors.size()>16)
        return reject(QStringLiteral("Select a rectangle and explicit floors."));
    for(int i=0;i<4;++i)
        if(!number(rect[i],65535,r[i])) return reject(QStringLiteral("Invalid zone coordinate."));
    if(r[0]>r[2] || r[1]>r[3] || qint64(r[2]-r[0]+1)*(r[3]-r[1]+1)*floors.size()>65536)
        return reject(QStringLiteral("Invalid zone rectangle or more than 65536 cells."));
    m_rect=QJsonArray{};m_floors=QJsonArray{};
    for(int n:r)m_rect.append(n);
    QStringList args{"-B",script,"--map",map,"--rect"};
    for(int n:r)args<<QString::number(n);
    args<<"--floors";
    int previous=-1;
    for(const auto &v:floors){
        int z;
        if(!number(v,15,z)||z<=previous)return reject(QStringLiteral("Floors must be sorted, unique and in 0–15."));
        m_floors.append(z);args<<QString::number(z);previous=z;
    }
    m_zoneKind=c.value("kind").toString();m_zoneOperation=c.value("operation").toString();m_zoneKey=c.value("key").toString();
    QString brush;
    if(!zoneBrushArgument(QJsonObject::fromVariantMap(c).value("brushRuns"),m_rect,m_floors,brush)
       ||(c.value("brushActive").toBool()&&brush.isEmpty()))
        return reject(QStringLiteral("Invalid or empty brush geometry. Paint exact cells before reviewing."));
    if(!brush.isEmpty())args<<"--brush"<<brush;
    static const QRegularExpression slug(QStringLiteral("^[a-z0-9][a-z0-9-]{0,47}$"));
    if(m_zoneKind.isEmpty()){
        if(!m_zoneOperation.isEmpty()||!m_zoneKey.isEmpty())return reject(QStringLiteral("Inspect does not take draft fields."));
        args<<"--scan";
    }else{
        if(!QStringList{"protection","arena","no-landing"}.contains(m_zoneKind)
            || (m_zoneOperation!="add" && !(m_zoneKind=="protection"&&m_zoneOperation=="remove"))
            || !slug.match(m_zoneKey).hasMatch())return reject(QStringLiteral("Choose a supported zone operation and stable lowercase key."));
        args<<"--review"<<m_zoneKind<<"--operation"<<m_zoneOperation<<"--key"<<m_zoneKey;
    }
    m_targetName=QFileInfo(map).fileName();
    m_zoneRequest=QJsonObject::fromVariantMap(c);
    m_zoneInputs={repo,script,localPath(c.value("python")),map};
    return launch(repo,m_zoneInputs[2],args,QStringLiteral("Reading saved-map zone evidence (no writes)…"));
}
bool BbtkRegionScan::currentZoneReport(const QVariantMap &c) const
{
    return hasZoneReport() && QJsonObject::fromVariantMap(c)==m_zoneRequest;
}
bool BbtkRegionScan::canStageZone() const
{
    if(!hasZoneReport()||m_zoneKind!="protection"||!m_zoneReport.value("blockingTiles").toObject().isEmpty())return false;
    const auto counts=m_zoneReport.value("counts").toObject().value("decisions").toObject();
    return counts.value(m_zoneOperation=="add"?"SET_PZ_BIT":"CLEAR_PZ_BIT").toInt()>0;
}
bool BbtkRegionScan::stageZone(const QVariantMap &c,const QString &scratchText,bool confirmed)
{
    if(!confirmed||!canStageZone()||!currentZoneReport(c)||m_zoneInputs.size()!=4)return false;
    const auto repoText=localPath(c.value("repository"));
    const auto repo=QDir::isAbsolutePath(repoText)?QDir(repoText).canonicalPath():QString{};
    const auto script=repo.isEmpty()?QString{}:inputFile(QDir(repo).filePath("tools/zone-editor.py"),"py");
    const auto map=inputFile(c.value("targetMap"),"otbm");
    const QStringList inputs{repo,script,localPath(c.value("python")),map};
    const auto rootText=localPath(scratchText);
    const auto scratch=QDir::isAbsolutePath(rootText)?QDir(rootText).canonicalPath():QString{};
    if(inputs!=m_zoneInputs || repo.isEmpty() || script.isEmpty() || map.isEmpty())return reject(QStringLiteral("Zone inputs changed; review again."));
    const auto fold=[](QString p){
#ifdef Q_OS_WIN
        return QDir::cleanPath(QDir::fromNativeSeparators(p)).toCaseFolded();
#else
        return QDir::cleanPath(p);
#endif
    };
    const auto overlap=[&](const QString &other){
        const auto a=fold(scratch),b=fold(other);
        const auto below=[](const QString &x,const QString &y){return x==y||x.startsWith(y.endsWith('/')?y:y+'/');};
        return below(a,b)||below(b,a);
    };
    const QStringList protectedNames{"working-world","original source","original-source","baseline","baselines","local-test-game","builds","editor","production"};
    if(scratch.isEmpty()||!QFileInfo(scratch).isDir()||overlap(repo)||overlap(QFileInfo(map).absolutePath()))
        return reject(QStringLiteral("Choose an existing scratch directory separate from checkout and saved map."));
    for(const auto &part:QDir::fromNativeSeparators(scratch).split('/'))
        if(protectedNames.contains(part.toCaseFolded()))return reject(QStringLiteral("Protected directory is not a zone scratch root."));
    const auto sha=m_zoneReport.value("reviewSha256").toString();
    static const QRegularExpression hash(QStringLiteral("^[0-9a-f]{64}$"));
    if(!hash.match(sha).hasMatch())return reject(QStringLiteral("Missing approved zone review hash."));
    m_mode=Mode::ZoneStage;m_zoneScratch=scratch;m_zoneReceipt=QJsonObject{};
    m_zoneCandidateMap.clear();m_zoneDirectory.clear();m_zoneRestoredMap.clear();
    QStringList args{"-B",script,"--stage-protection","--map",map,"--rect"};
    for(const auto &v:m_zoneReport.value("selection").toObject().value("rect").toArray())args<<QString::number(v.toInt());
    args<<"--floors";
    for(const auto &v:m_zoneReport.value("selection").toObject().value("floors").toArray())args<<QString::number(v.toInt());
    QString brush;
    if(!zoneBrushArgument(m_zoneReport.value("selection").toObject().value("brushRuns"),m_rect,m_floors,brush))
        return reject(QStringLiteral("Invalid approved brush geometry."));
    if(!brush.isEmpty())args<<"--brush"<<brush;
    args<<"--operation"<<m_zoneOperation<<"--key"<<m_zoneKey<<"--scratch-root"<<scratch
        <<"--expected-review-sha"<<sha<<"--confirm-protection-only";
    return launch(repo,inputs[2],args,QStringLiteral("Staging native PZ-only backup and map candidate…"));
}
bool BbtkRegionScan::restoreZone(bool confirmed)
{
    if(!confirmed||!canRestoreZone()||m_zoneInputs.size()!=4)return false;
    const auto repo=m_zoneInputs[0],script=m_zoneInputs[1];
    if(inputFile(script,"py")!=script||QDir(repo).canonicalPath()!=repo
       ||QDir(m_zoneScratch).canonicalPath()!=m_zoneScratch
       ||QFileInfo(m_zoneDirectory).canonicalFilePath()!=m_zoneDirectory)return false;
    m_mode=Mode::ZoneRestore;m_zoneRestoredMap.clear();
    return launch(repo,m_zoneInputs[2],{"-B",script,"--restore-protection",m_zoneDirectory,
        "--scratch-root",m_zoneScratch,"--confirm-protection-only"},QStringLiteral("Restoring a separate verified PZ backup…"));
}
QVariantList BbtkRegionScan::zoneRuns(int floor) const
{
    QVariantList out;
    if(!hasZoneReport() || floor<0 || floor>15)return out;
    for(const auto &value:m_zoneReport.value("runs").toArray()){
        const auto row=value.toObject();
        if(row.value("z").toInt(-1)==floor)out.append(row.toVariantMap());
    }
    return out;
}
bool BbtkRegionScan::copyZoneReview(const QVariantMap &c) const
{
    return currentZoneReport(c) && copyResult(m_report);
}
namespace {
bool zoneArtifactHash(const QString &s)
{
    static const QRegularExpression pattern(QStringLiteral("^[0-9a-f]{64}$"));
    return pattern.match(s).hasMatch();
}
QJsonObject zoneArtifactFile(const QString &path)
{
    QFile f(path);
    if(!f.open(QIODevice::ReadOnly)||f.size()>1024*1024)return {};
    QJsonParseError error;
    const auto doc=QJsonDocument::fromJson(f.readAll(),&error);
    return error.error==QJsonParseError::NoError&&doc.isObject()?doc.object():QJsonObject{};
}
bool zoneLibraryShape(const QJsonObject &obj)
{
    const auto ready=obj.value("readyToActivate");
    const auto schema=obj.value("schema").toString();
    if(obj.size()!=6||(schema!="bbtk-zone-library-v1"&&schema!="bbtk-zone-library-v2")
       ||obj.value("status").toString()!="REVIEWED_CANDIDATE"||!ready.isBool()||ready.toBool()
       ||!obj.value("source").isObject()||!obj.value("zones").isArray()
       ||!zoneArtifactHash(obj.value("librarySha256").toString()))return false;
    const auto rows=obj.value("zones").toArray();
    if(rows.size()>512)return false;
    QString previous;
    bool painted=false;
    static const QRegularExpression key(QStringLiteral("^bbtk\\.zone\\.[a-z0-9][a-z0-9-]{0,47}$"));
    for(const auto &v:rows){
        const auto r=v.toObject();
        const auto k=r.value("key").toString(),kind=r.value("kind").toString();
        const bool mask=r.contains("brushRuns");
        if(r.size()!=(mask?7:6)||!key.match(k).hasMatch()||(!previous.isEmpty()&&k<=previous)
           ||(kind!="arena"&&kind!="no-landing")||r.value("policy").toString()!=(kind=="arena"?"CUSTOM_ARENA_REFERENCE_ONLY":"BLOCK_FLY_LANDING_ONLY")
           ||!r.value("rect").isArray()||r.value("rect").toArray().size()!=4||!r.value("floors").isArray()
           ||r.value("floors").toArray().isEmpty()||!zoneArtifactHash(r.value("reviewSha256").toString()))return false;
        QString brush;
        if(mask&&(!zoneBrushArgument(r.value("brushRuns"),r.value("rect").toArray(),r.value("floors").toArray(),brush)||brush.isEmpty()))return false;
        painted=painted||mask;previous=k;
    }
    if(painted!=(schema=="bbtk-zone-library-v2"))return false;
    // Python validates the canonical library digest, exact saved map and geometry.
    // The native bridge additionally binds the returned source and complete rows
    // to the specific request below; never treats the checksum as authorization.
    return true;
}
}
bool BbtkRegionScan::startZoneLibraryJob(const QVariantMap &c,const QString &action,
    const QString &library,const QString &expectedSha,const QString &removeKey,bool confirmed)
{
    if(busy()||!QStringList{"inspect","add","remove","export","export-arena"}.contains(action)
       ||(action!="inspect"&&!confirmed))return false;
    const auto repoText=localPath(c.value("repository"));
    const auto repo=QDir::isAbsolutePath(repoText)?QDir(repoText).canonicalPath():QString{};
    const auto map=inputFile(c.value("targetMap"),"otbm");
    const auto python=localPath(c.value("python"));
    const bool exporting=action=="export"||action=="export-arena";
    const auto script=repo.isEmpty()?QString{}:inputFile(QDir(repo).filePath(exporting?"tools/zone-candidate.py":"tools/zone-library.py"),"py");
    if(repo.isEmpty()||map.isEmpty()||script.isEmpty()||!QDir(repo).relativeFilePath(script).startsWith("tools/"))return false;
    const auto libraryPath=library.trimmed().isEmpty()?QString{}:inputFile(library,"json");
    if(!library.trimmed().isEmpty()&&libraryPath.isEmpty())return false;
    if(action!="add"&&libraryPath.isEmpty())return false;
    QJsonObject prior,source;
    QMap<QString,QJsonObject> expected;
    if(!libraryPath.isEmpty()){
        prior=zoneArtifactFile(libraryPath);
        if(!zoneLibraryShape(prior)||(action!="inspect"&&expectedSha!=prior.value("librarySha256").toString()))return false;
        source=prior.value("source").toObject();
        if(source.value("map").toObject().value("name").toString()!=QFileInfo(map).fileName())return false;
        for(const auto &v:prior.value("zones").toArray()){
            const auto r=v.toObject();expected.insert(r.value("key").toString(),r);
        }
    }
    QStringList args{"-B",script};
    if(action=="inspect"){
        args<<"--inspect"<<"--map"<<map<<"--library"<<libraryPath;
    }else if(exporting){
        args<<"--map"<<map<<"--library"<<libraryPath<<"--repository"<<repo
            <<"--expected-library-sha"<<expectedSha<<"--confirm-test-only";
        if(action=="export-arena")args<<"--include-arena";
    }else if(action=="remove"){
        static const QRegularExpression slug(QStringLiteral("^[a-z0-9][a-z0-9-]{0,47}$"));
        if(!slug.match(removeKey).hasMatch()||!expected.remove(QStringLiteral("bbtk.zone.")+removeKey))return false;
        args<<"--remove"<<"--map"<<map<<"--library"<<libraryPath<<"--expected-library-sha"<<expectedSha
            <<"--key"<<removeKey<<"--confirm-candidate-only";
    }else{
        if(!currentZoneReport(c)||m_zoneInputs.size()!=4||m_zoneInputs[0]!=repo||m_zoneInputs[2]!=python||m_zoneInputs[3]!=map
           ||!QStringList{"arena","no-landing"}.contains(m_zoneKind)||m_zoneOperation!="add"
           ||!m_zoneReport.value("blockingTiles").toObject().isEmpty()
           ||m_zoneReport.value("counts").toObject().value("decisions").toObject().value("OVERLAY_CANDIDATE").toInt()<=0)return false;
        const auto reviewSha=m_zoneReport.value("reviewSha256").toString();
        const auto reviewedSource=m_zoneReport.value("map").toObject(),draft=m_zoneReport.value("draft").toObject();
        if(!zoneArtifactHash(reviewSha)||(!source.isEmpty()&&source!=reviewedSource))return false;
        source=reviewedSource;
        const auto key=draft.value("key").toString();
        if(expected.contains(key))return false;
        const auto selection=m_zoneReport.value("selection").toObject();
        QJsonObject definition{{"key",key},{"kind",m_zoneKind},{"policy",draft.value("policy")},
            {"rect",selection.value("rect")},{"floors",selection.value("floors")},{"reviewSha256",reviewSha}};
        QString brush;
        if(!zoneBrushArgument(selection.value("brushRuns"),selection.value("rect").toArray(),selection.value("floors").toArray(),brush))return false;
        if(!brush.isEmpty())definition.insert("brushRuns",selection.value("brushRuns"));
        expected.insert(key,definition);
        args<<"--add"<<m_zoneKind<<"--map"<<map<<"--key"<<m_zoneKey<<"--rect";
        for(const auto &v:selection.value("rect").toArray())args<<QString::number(v.toInt());
        args<<"--floors";
        for(const auto &v:selection.value("floors").toArray())args<<QString::number(v.toInt());
        if(!brush.isEmpty())args<<"--brush"<<brush;
        args<<"--expected-review-sha"<<reviewSha<<"--confirm-candidate-only";
        if(!libraryPath.isEmpty())args<<"--library"<<libraryPath<<"--expected-library-sha"<<expectedSha;
    }
    QJsonArray rows;
    for(auto it=expected.constBegin();it!=expected.constEnd();++it)rows.append(it.value());
    resetZone();resetBuilder();resetAssetResult();resetGeometryResult();
    m_package.clear();m_packageSha.clear();m_packageSummary.clear();m_questRows=QJsonArray{};m_questSearch.clear();m_planInput.reset();
    m_mode=exporting?Mode::ZoneExport:Mode::ZoneLibrary;
    m_zoneArtifactPrevious=prior;m_zoneArtifactSource=source;m_zoneArtifactExpectedRows=rows;
    m_zoneArtifactAction=action;m_zoneArtifactInputs={repo,map};
    return launch(repo,python,args,QStringLiteral("Checking saved-map Zone Library / test-only export…"));
}
bool BbtkRegionScan::acceptZoneArtifact(const QJsonObject &obj)
{
    if(m_stdout.trimmed().size()>1024*1024||m_zoneArtifactInputs.size()!=2)return false;
    QString sha;
    if(m_mode==Mode::ZoneLibrary){
        if(!zoneLibraryShape(obj)||obj.value("source")!=m_zoneArtifactSource
           ||obj.value("zones")!=m_zoneArtifactExpectedRows
           ||(m_zoneArtifactAction=="inspect"&&obj!=m_zoneArtifactPrevious))return false;
        sha=obj.value("librarySha256").toString();m_zoneArtifactRows=obj.value("zones").toArray();
    }else{
        const auto raw=obj.value("payloadJson").toString().toUtf8();
        sha=obj.value("payloadSha256").toString();
        if(obj.size()!=3||obj.value("schema").toString()!="bbtk-zone-candidate-envelope-v1"||!zoneArtifactHash(sha)
           ||QString::fromLatin1(QCryptographicHash::hash(raw,QCryptographicHash::Sha256).toHex())!=sha)return false;
        QJsonParseError error;
        const auto doc=QJsonDocument::fromJson(raw,&error);
        const auto p=doc.object(),runtime=p.value("runtime").toObject();
        const auto ready=p.value("readyToActivate");
        const bool includeArena=m_zoneArtifactAction=="export-arena";
        QJsonArray zones,arenas,excluded;
        bool painted=false;
        for(const auto &v:m_zoneArtifactExpectedRows){
            const auto row=v.toObject();
            QJsonObject geometry{{"key",row.value("key")},{"rect",row.value("rect")},{"floors",row.value("floors")}};
            if(row.contains("brushRuns")){
                geometry.insert("brushRuns",row.value("brushRuns"));
                if(row.value("kind").toString()!="arena"||includeArena)painted=true;
            }
            if(row.value("kind").toString()=="arena"){
                if(includeArena)arenas.append(geometry);
                else excluded.append(row.value("key"));
            }else zones.append(geometry);
        }
        const bool runtimeMatches=(includeArena||painted)?
            runtime.size()==4&&runtime.value("schema").toString()==(painted?"bbtk-zone-runtime-v3":"bbtk-zone-runtime-v2")
                &&runtime.value("arenas")==arenas&&(!zones.isEmpty()||!arenas.isEmpty()):
            runtime.size()==3&&runtime.value("schema").toString()=="bbtk-no-landing-runtime-v1"&&!zones.isEmpty();
        if(error.error!=QJsonParseError::NoError||!doc.isObject()||p.size()!=9
           ||p.value("schema").toString()!="bbtk-zone-candidate-envelope-v1"||p.value("status").toString()!="TEST_ONLY"
           ||!ready.isBool()||ready.toBool()||!zoneArtifactHash(p.value("worldSha256").toString())
           ||p.value("librarySha256")!=m_zoneArtifactPrevious.value("librarySha256")||p.value("source")!=m_zoneArtifactSource
           ||!runtimeMatches
           ||runtime.value("activation").toString()!="REVIEWED_CANDIDATE"||runtime.value("zones")!=zones
           ||p.value("excludedArenaKeys")!=excluded||!p.value("pending").toArray().contains(QJsonValue(QStringLiteral("TEST_BUILD_ADMISSION"))))return false;
    }
    m_zoneArtifact=m_stdout.trimmed();m_zoneArtifactSha=sha;m_report=m_zoneArtifact;
    m_summary=QStringLiteral("%1 — NOT activated.\nSHA-256: %2\nSave a new immutable JSON file in a separate scratch folder.")
        .arg(m_mode==Mode::ZoneLibrary?QStringLiteral("Verified library candidate"):(m_zoneArtifactAction=="export-arena"?QStringLiteral("Verified Zone + Arena practice test package"):QStringLiteral("Verified No Landing test package")),sha);
    m_status=QStringLiteral("Zone artifact ready; no map or game save changed.");
    emit changed();return true;
}
QString BbtkRegionScan::saveZoneArtifact(const QString &folder) const
{
    if(!hasZoneArtifact()||m_zoneArtifactInputs.size()!=2)return {};
    const auto text=localPath(folder),dir=QDir::isAbsolutePath(text)?QDir(text).canonicalPath():QString{};
    if(dir.isEmpty()||!QFileInfo(dir).isDir())return {};
    const auto fold=[](QString p){
#ifdef Q_OS_WIN
        return QDir::cleanPath(QDir::fromNativeSeparators(p)).toCaseFolded();
#else
        return QDir::cleanPath(p);
#endif
    };
    const auto overlap=[&](const QString &other){
        const auto a=fold(dir),b=fold(other);
        const auto below=[](const QString &x,const QString &y){return x==y||x.startsWith(y.endsWith('/')?y:y+'/');};
        return below(a,b)||below(b,a);
    };
    if(overlap(m_zoneArtifactInputs[0])||overlap(QFileInfo(m_zoneArtifactInputs[1]).absolutePath()))return {};
    const QStringList protectedNames{"working-world","original source","original-source","baseline","baselines","local-test-game","builds","editor","production","dist"};
    for(const auto &part:QDir::fromNativeSeparators(dir).split('/'))if(protectedNames.contains(part.toCaseFolded()))return {};
    const auto name=(zoneArtifactIsLibrary()?QStringLiteral("zone-library-"):QStringLiteral("zone-candidate-"))+m_zoneArtifactSha+".json";
    const auto final=QDir(dir).filePath(name);
    if(QFileInfo::exists(final)||QFileInfo(final).isSymLink())return {};
    QTemporaryFile tmp(QDir(dir).filePath(".bbtk-zone-artifact-XXXXXX.tmp"));
    if(!tmp.open()||tmp.write(m_zoneArtifact)!=m_zoneArtifact.size()||!tmp.flush())return {};
    tmp.close();if(!tmp.rename(final))return {};tmp.setAutoRemove(false);return final;
}
bool BbtkRegionScan::startBuilderChoices(const QVariantMap &c)
{
    return startBuilderJob(c,QString{},false);
}
bool BbtkRegionScan::startBuilderReview(const QVariantMap &c,const QString &draftJson)
{
    return startBuilderJob(c,draftJson,true);
}
bool BbtkRegionScan::startBuilderExport(const QVariantMap &c,const QString &draftJson,bool confirmed)
{
    if (busy() || !confirmed || !currentBuilderDraft(draftJson)) return false;
    const auto review=QJsonDocument::fromJson(m_report).object();
    const auto reviewSha=review.value("reviewSha256").toString();
    static const QRegularExpression hash(QStringLiteral("^[0-9a-f]{64}$"));
    const auto repoText=localPath(c.value("repository"));
    const auto repo=QDir::isAbsolutePath(repoText) ? QDir(repoText).canonicalPath() : QString{};
    const auto script=repo.isEmpty()?QString{}:inputFile(QDir(repo).filePath("tools/quest-builder.py"),"py");
    const auto map=inputFile(c.value("targetMap"),"otbm");
    const auto python=localPath(c.value("python"));
    const QStringList inputs{repo,script,python,map};
    if (repo.isEmpty() || script.isEmpty() || map.isEmpty() || inputs!=m_builderInputs
        || !hash.match(reviewSha).hasMatch()) {
        resetBuilder();
        m_report.clear();
        m_summary.clear();
        m_status=QStringLiteral("Inputs changed — reload saved-map choices and review again.");
        emit changed();
        return false;
    }
    m_mode=Mode::BuilderExport;
    resetBuilderCandidate();
    m_builderExportReview=review;
    m_planInput=std::make_unique<QTemporaryFile>(QDir::temp().filePath("bbtk-quest-export-XXXXXX.json"));
    const auto normalized=QJsonDocument(m_builderReviewed).toJson(QJsonDocument::Compact);
    if (!m_planInput->open() || m_planInput->write(normalized)!=normalized.size() || !m_planInput->flush())
        return reject(QStringLiteral("Cannot prepare temporary reviewed quest draft."));
    m_planInput->close();
    const QStringList args{"-B",script,"--export-candidate",m_planInput->fileName(),"--map",map,
                           "--expected-review-sha",reviewSha,"--confirm-test-only"};
    return launch(repo,python,args,QStringLiteral("Checking exact world export and preparing test-only quest package…"));
}
bool BbtkRegionScan::startBuilderJob(const QVariantMap &c,const QString &draftJson,bool review)
{
    if (busy()) return false;
    resetZone();
    m_mode=review ? Mode::BuilderReview : Mode::BuilderChoices;
    m_report.clear(); m_summary.clear(); m_planInput.reset();
    m_questRows=QJsonArray{}; m_questSearch.clear();
    resetAssetResult(); resetGeometryResult();
    if (!review) resetBuilder();
    else resetBuilderCandidate();
    m_builderSubmitted=QJsonObject{};
    m_builderReviewed=QJsonObject{};
    m_builderDetail.clear();
    const auto repoText=localPath(c.value("repository"));
    const auto repo=QDir::isAbsolutePath(repoText) ? QDir(repoText).canonicalPath() : QString{};
    if (repo.isEmpty()) return reject(QStringLiteral("Choose the trusted BBTK checkout."));
    const auto script=inputFile(QDir(repo).filePath("tools/quest-builder.py"),"py");
    if (script.isEmpty() || !QDir(repo).relativeFilePath(script).startsWith(QStringLiteral("tools/")))
        return reject(QStringLiteral("Quest Builder script missing from the trusted BBTK checkout."));
    const auto map=inputFile(c.value("targetMap"),"otbm");
    if (map.isEmpty()) return reject(QStringLiteral("Choose a saved target OTBM for Quest Builder."));
    const auto python=localPath(c.value("python"));
    const QStringList inputs{repo,script,python,map};
    QStringList args{"-B",script};
    if (review) {
        if (!hasBuilderChoices() || inputs!=m_builderInputs) {
            resetBuilder();
            return reject(QStringLiteral("Quest Builder inputs changed; reload saved-map choices."));
        }
        const auto bytes=draftJson.toUtf8();
        if (bytes.size()>1024*1024)
            return reject(QStringLiteral("Quest draft exceeds 1 MiB."));
        QJsonParseError error;
        const auto doc=QJsonDocument::fromJson(bytes,&error);
        const auto object=doc.object();
        if (error.error!=QJsonParseError::NoError || !doc.isObject()
            || object.value("schema").toString()!="bbtk-quest-drafts-v1"
            || object.value("activation").toString()!="NONE" || !object.value("quests").isArray())
            return reject(QStringLiteral("Only inert Quest Builder drafts can be validated."));
        m_builderSubmitted=object;
        // UI-generated JSON is serialized once, without reading a clipboard
        // or accepting any script or output path. Python checks all fields.
        const auto normalized=doc.toJson(QJsonDocument::Compact);
        m_planInput=std::make_unique<QTemporaryFile>(QDir::temp().filePath("bbtk-quest-XXXXXX.json"));
        if (!m_planInput->open() || m_planInput->write(normalized)!=normalized.size() || !m_planInput->flush())
            return reject(QStringLiteral("Cannot prepare temporary quest draft."));
        m_planInput->close();
        args<<"--validate"<<m_planInput->fileName();
    } else {
        m_builderInputs=inputs;
        args<<"--choices";
    }
    args<<"--map"<<map;
    m_targetName=QFileInfo(map).fileName();
    return launch(repo,python,args,review ? QStringLiteral("Validating inert quest draft against saved map…")
                                         : QStringLiteral("Loading base catalogue and saved NPC placements…"));
}
bool BbtkRegionScan::startAssetPlan(const QVariantMap &c)
{
    return startJob(c, Mode::AssetPlan);
}
bool BbtkRegionScan::stageAssets(const QVariantMap &c)
{
    if (!canStageAssets() || !c.value("confirmAssetSync").toBool()) return false;
    return startJob(c, Mode::AssetStage);
}
bool BbtkRegionScan::canStageGeometry() const
{
    if (busy() || !hasPlan() || m_geometryPlan.isEmpty()) return false;
    const auto placement=m_geometryPlan.value("placement").toObject();
    if (placement.value("occupiedTiles").toInt(-1)!=0 || m_geometryPlan.value("unresolvedAssets").toInt(-1)!=0)
        return false;
    const auto blockers=m_geometryPlan.value("blockers").toArray();
    for (const auto b:blockers) {
        const auto key=b.toString();
        if (key!="SOURCE_RIGHTS_REVIEW_REQUIRED" && key!="COLLISION_AND_FLOORCHANGE_QA_REQUIRED"
            && key!="PASTE_TRANSACTION_NOT_IMPLEMENTED") return false;
    }
    return !blockers.isEmpty();
}
bool BbtkRegionScan::stageGeometry(const QVariantMap &c)
{
    if (!canStageGeometry() || !c.value("confirmGeometryOnly").toBool()) return false;
    return startJob(c,Mode::GeometryStage);
}
bool BbtkRegionScan::restoreGeometry(bool confirmed)
{
    if (!confirmed || !canRestoreGeometry() || m_geometryInputs.size()!=8) return false;
    const auto repo=m_geometryInputs[0];
    const auto script=m_geometryInputs[1];
    if (inputFile(script,"py")!=script
        || QDir(m_geometryScratch).canonicalPath()!=m_geometryScratch
        || QFileInfo(m_geometryDirectory).canonicalFilePath()!=m_geometryDirectory)
        return false;
    m_mode=Mode::GeometryRestore;
    m_restoredMap.clear();
    return launch(repo,m_geometryInputs[6],{"-B",script,"--restore-geometry",m_geometryDirectory,
                   "--scratch-root",m_geometryScratch},QStringLiteral("Restoring a new verified backup copy…"));
}
bool BbtkRegionScan::startJob(const QVariantMap &c, Mode mode)
{
    if (busy()) return false;
    resetZone();
    const bool asset = mode == Mode::AssetPlan || mode == Mode::AssetStage;
    const bool geometry = mode == Mode::GeometryStage;
    const bool quest = mode == Mode::QuestReference;
    resetBuilder();
    m_questRows=QJsonArray{};
    m_questSearch.clear();
    if (mode != Mode::AssetStage) resetAssetResult();
    if (!geometry) resetGeometryResult();
    m_mode = mode;
    m_planInput.reset();
    m_report.clear();
    if (mode != Mode::Plan && !asset && !geometry && !quest) {
        m_package.clear();
        m_packageSummary.clear();
        m_packageSha.clear();
    } else if (!hasPackage()) {
        return reject(QStringLiteral("Prepare a Smart Copy package first."));
    }
    const bool preview = mode == Mode::Preview;
    if (preview) resetPreview();
    const QString repoText = localPath(c.value("repository"));
    const QString repo = QDir::isAbsolutePath(repoText) ? QDir(repoText).canonicalPath() : QString{};
    if (repo.isEmpty())
        return reject(QStringLiteral("Choose the trusted BBTK scanner repository."));
    const QString script = inputFile(QDir(repo).filePath(asset ? "tools/smart-region-assets.py" : "tools/smart-region-scan.py"), "py");
    // Do not permit a repository symlink to redirect execution elsewhere.
    if (script.isEmpty() || !QDir(repo).relativeFilePath(script).startsWith(QStringLiteral("tools/")))
        return reject(QStringLiteral("Required Smart Region tool is missing from this trusted BBTK checkout."));
    const QString map = inputFile(c.value("map"), "otbm");
    const QString source = inputFile(c.value("sourceProfile"), "json");
    const QString target = inputFile(c.value("targetProfile"), "json");
    if (map.isEmpty() || source.isEmpty() || ((mode == Mode::Scan || mode == Mode::Plan || asset || geometry || quest) && target.isEmpty()))
        return reject(QStringLiteral("Choose an existing source OTBM and required explicit JSON profile(s)."));
    const auto rect = c.value("rect").toList();
    if (rect.size() != 4) return reject(QStringLiteral("Enter four rectangle coordinates."));
    int r[4];
    for (int i = 0; i < 4; ++i)
        if (!number(rect[i], 65535, r[i])) return reject(QStringLiteral("Invalid X/Y coordinate."));
    int top, bottom;
    if (r[0] > r[2] || r[1] > r[3]
        || !number(c.value("top"), 15, top) || !number(c.value("bottom"), 15, bottom)
        || top > bottom)
        return reject(QStringLiteral("Invalid rectangle or floor range."));
    if (qint64(r[2]-r[0]+1) * qint64(r[3]-r[1]+1) * (bottom-top+1) > 1000000)
        return reject(QStringLiteral("Selection exceeds the one-million-cell scanner limit."));
    if (preview && (top != bottom || r[2]-r[0]+1 > 64 || r[3]-r[1]+1 > 64))
        return reject(QStringLiteral("Preview requires one floor and at most 64 × 64 tiles."));

    QStringList args{"-B",script,"--map",map,"--source-profile",source};
    m_rect = QJsonArray{};
    for (const int n : r) m_rect.append(n);
    m_floors = QJsonArray{};
    for (int z = top; z <= bottom; ++z) m_floors.append(z);
    if (mode == Mode::Plan || asset || geometry || quest) {
        const auto payload = QJsonDocument::fromJson(m_package).object().value("payload").toObject();
        const auto selection = payload.value("selection").toObject();
        const auto origin = payload.value("provenance").toObject().value("map").toObject();
        if (selection.value("rect").toArray() != m_rect || selection.value("floors").toArray() != m_floors
            || origin.value("name").toString() != QFileInfo(map).fileName())
            return reject(QStringLiteral("Source selection changed. Prepare a new Smart Copy package."));
        const QString targetMap = inputFile(c.value("targetMap"), "otbm");
        if (targetMap.isEmpty() || targetMap == map)
            return reject(QStringLiteral("Choose a separate saved destination OTBM."));
        if (!asset) {
        const auto anchor = c.value("anchor").toList();
        int x,y,z;
        if (targetMap.isEmpty() || targetMap == map || anchor.size()!=3
            || !number(anchor[0],65535,x) || !number(anchor[1],65535,y) || !number(anchor[2],15,z))
            return reject(QStringLiteral("Choose a separate saved destination OTBM and a valid X/Y/Z anchor."));
        if (x+r[2]-r[0]>65535 || y+r[3]-r[1]>65535 || z+bottom-top>15)
            return reject(QStringLiteral("Destination footprint extends beyond X/Y/Z bounds."));
        m_targetName=QFileInfo(targetMap).fileName();
        const QJsonArray requestedAnchor{x,y,z};
        if (geometry && requestedAnchor!=m_geometryPlan.value("placement").toObject().value("anchor").toArray())
            return reject(QStringLiteral("Destination anchor changed; run Smart Paste Preview again."));
        m_planAnchor=requestedAnchor;
        m_planRect=QJsonArray{x,y,x+r[2]-r[0],y+r[3]-r[1]};
        m_planFloors=QJsonArray{};
        for (int f=z;f<=z+bottom-top;++f) m_planFloors.append(f);
        }
        m_targetName=QFileInfo(targetMap).fileName();
        // The package stays in memory. Only a private, auto-removed temporary
        // file is handed to the read-only Python planner; no clipboard read.
        m_planInput=std::make_unique<QTemporaryFile>(QDir::temp().filePath("bbtk-region-XXXXXX.json"));
        if (!m_planInput->open() || m_planInput->write(m_package)!=m_package.size() || !m_planInput->flush())
            return reject(QStringLiteral("Cannot stage temporary Smart Copy input."));
        m_planInput->close();
        if (asset) {
            const QStringList inputs{repo,script,map,source,targetMap,target,localPath(c.value("python")),m_packageSha};
            if (mode == Mode::AssetStage) {
                if (inputs != m_assetInputs || m_assetPlan.isEmpty())
                    return reject(QStringLiteral("Asset inputs changed; preview the asset sync again."));
                const auto rootText=localPath(c.value("scratchRoot"));
                m_assetScratch=QDir::isAbsolutePath(rootText) ? QDir(rootText).canonicalPath() : QString{};
                if (m_assetScratch.isEmpty())
                    return reject(QStringLiteral("Choose an existing isolated scratch directory."));
            } else m_assetInputs=inputs;
            args << (mode == Mode::AssetStage ? "--stage" : "--plan")
                 << "--package" << m_planInput->fileName()
                 << "--target-map" << targetMap << "--target-profile" << target;
            if (mode == Mode::AssetStage)
                args << "--scratch-root" << m_assetScratch
                     << "--expected-plan-sha" << m_assetPlan.value("planSha256").toString()
                     << "--confirm-asset-sync";
        } else {
            const QStringList inputs{repo,script,map,source,targetMap,target,localPath(c.value("python")),m_packageSha};
            if (geometry) {
                if (inputs!=m_geometryInputs || m_geometryPlan.isEmpty())
                    return reject(QStringLiteral("Geometry inputs changed; preview again."));
                const auto rootText=localPath(c.value("geometryScratch"));
                m_geometryScratch=QDir::isAbsolutePath(rootText) ? QDir(rootText).canonicalPath() : QString{};
                if (m_geometryScratch.isEmpty())
                    return reject(QStringLiteral("Choose an existing isolated map scratch directory."));
                m_geometryAllowRemap=c.value("allowEquivalentRemap").toBool();
            } else m_geometryInputs=inputs;
            args << (geometry ? "--stage-geometry" : quest ? "--quest-reference" : "--plan-paste") << m_planInput->fileName()
                 << "--target-map" << targetMap << "--target-profile" << target
                 << "--anchor" << QString::number(m_planAnchor[0].toInt())
                 << QString::number(m_planAnchor[1].toInt()) << QString::number(m_planAnchor[2].toInt());
            if (quest) {
                for (const auto key:{"sourceRoot","targetRoot"}) {
                    const auto text=localPath(c.value(key));
                    if (text.isEmpty()) continue;
                    const auto root=QDir::isAbsolutePath(text) ? QDir(text).canonicalPath() : QString{};
                    if (root.isEmpty())
                        return reject(QStringLiteral("Choose an existing optional OT reference root."));
                    args << (QString::fromLatin1(key)=="sourceRoot" ? "--source-root" : "--target-root") << root;
                }
            }
            if (geometry) {
                args << "--scratch-root" << m_geometryScratch
                     << "--expected-plan-sha" << m_geometryPlan.value("planSha256").toString()
                     << "--confirm-geometry-only";
                if (m_geometryAllowRemap) args << "--allow-equivalent-remap";
            }
        }
    } else {
        if (preview) args << "--preview";
        else if (mode == Mode::Package) args << "--package";
        else args << "--target-profile" << target;
        args << "--rect";
        for (const int n : r) args << QString::number(n);
        args << "--floors";
        for (int z = top; z <= bottom; ++z) args << QString::number(z);
    }
    m_mapName = QFileInfo(map).fileName();
    const auto status = preview ? QStringLiteral("Rendering isolated source preview…")
        : mode == Mode::Package ? QStringLiteral("Creating inert Smart Copy package…")
        : mode == Mode::Plan ? QStringLiteral("Checking saved destination and source package…")
        : quest ? QStringLiteral("Reading quest references and checking source/target IDs…")
        : mode == Mode::AssetPlan ? QStringLiteral("Planning missing static catalogue assets…")
        : mode == Mode::AssetStage ? QStringLiteral("Creating isolated catalogue backup and candidate…")
        : geometry ? QStringLiteral("Creating isolated map backup and geometry candidate…")
        : QStringLiteral("Scanning source in a separate read-only process…");
    return launch(repo,localPath(c.value("python")),args,status);
}
bool BbtkRegionScan::launch(const QString &repo, const QString &interpreter, const QStringList &args, const QString &status)
{
    const auto python=interpreter.isEmpty() ? QStringLiteral("python") : interpreter;
    auto env = QProcessEnvironment::systemEnvironment();
    env.remove(QStringLiteral("PYTHONPATH"));
    env.remove(QStringLiteral("PYTHONHOME"));
    env.insert(QStringLiteral("PYTHONUTF8"), QStringLiteral("1"));
    env.insert(QStringLiteral("PYTHONDONTWRITEBYTECODE"), QStringLiteral("1"));
    m_process.setProcessEnvironment(env);
    m_process.setWorkingDirectory(repo);
    m_stdout.clear(); m_stderr.clear(); m_report.clear(); m_summary.clear(); m_stopReason.clear();
    m_busy = true;
    m_status = status;
    emit changed();
    m_timeout.start();
    m_process.start(python, args);
    return true;
}
void BbtkRegionScan::readOutput()
{
    const QByteArray out = m_process.readAllStandardOutput();
    const QByteArray err = m_process.readAllStandardError();
    if (!m_busy) return;
    if (out.size() > maxOutput - m_stdout.size()) {
        m_stopReason = QStringLiteral("Scan report exceeds the 16 MiB limit. Select a smaller region.");
        m_stdout.clear();
        m_process.kill();
        return;
    }
    if (m_stopReason.isEmpty()) m_stdout += out;
    m_stderr += err.left(maxError - std::min(maxError,m_stderr.size()));
}
void BbtkRegionScan::finish(int code, QProcess::ExitStatus exit)
{
    if (!m_busy) return;
    m_timeout.stop();
    readOutput();
    m_busy = false;
    m_planInput.reset();
    if (!m_stopReason.isEmpty()) { reject(m_stopReason); return; }
    if (exit != QProcess::NormalExit || code != 0) {
        reject(QStringLiteral("Scan failed: ") + QString::fromUtf8(m_stderr).trimmed().left(4000));
        return;
    }
    QJsonParseError error;
    const auto doc = QJsonDocument::fromJson(m_stdout, &error);
    const auto obj = doc.object();
    if (m_mode == Mode::GeometryStage || m_mode == Mode::GeometryRestore) {
        const bool valid=error.error == QJsonParseError::NoError && doc.isObject()
            && (m_mode==Mode::GeometryStage ? acceptGeometryStage(obj) : acceptGeometryRestore(obj));
        if (!valid) reject(QStringLiteral("Invalid or mismatched geometry transaction result; no activation authorized."));
        return;
    }
    if (m_mode == Mode::AssetPlan || m_mode == Mode::AssetStage) {
        const bool valid=error.error == QJsonParseError::NoError && doc.isObject()
            && (m_mode == Mode::AssetPlan ? acceptAssetPlan(obj) : acceptAssetStage(obj));
        if (!valid) reject(QStringLiteral("Invalid or mismatched asset sync result; no activation authorized."));
        return;
    }
    if (m_mode == Mode::ZoneStage || m_mode == Mode::ZoneRestore) {
        const bool valid=error.error==QJsonParseError::NoError && doc.isObject()
            && (m_mode==Mode::ZoneStage?acceptZoneStage(obj):acceptZoneRestore(obj));
        if(!valid)reject(QStringLiteral("Invalid or mismatched PZ transaction; no activation authorized."));
        return;
    }
    if (m_mode == Mode::ZoneLibrary || m_mode == Mode::ZoneExport) {
        if(error.error!=QJsonParseError::NoError||!doc.isObject()||!acceptZoneArtifact(obj))
            reject(QStringLiteral("Invalid or mismatched Zone Library / export; no activation authorized."));
        return;
    }
    if (m_mode == Mode::ZoneReview) {
        if (error.error!=QJsonParseError::NoError || !doc.isObject() || !acceptZoneReview(obj))
            reject(QStringLiteral("Invalid, active or mismatched zone report; no changes authorized."));
        return;
    }
    if (m_mode == Mode::BuilderExport) {
        if (error.error!=QJsonParseError::NoError || !doc.isObject() || !acceptBuilderExport(obj))
            reject(QStringLiteral("Invalid, active or mismatched candidate export. Review again; no package accepted."));
        return;
    }
    if (m_mode == Mode::BuilderChoices || m_mode == Mode::BuilderReview) {
        const bool valid=error.error==QJsonParseError::NoError && doc.isObject()
            && (m_mode==Mode::BuilderChoices ? acceptBuilderChoices(obj) : acceptBuilderReview(obj));
        if (!valid) reject(QStringLiteral("Invalid, active or stale Quest Builder result; reload choices and validate again."));
        return;
    }
    if (m_mode == Mode::QuestReference) {
        if (error.error != QJsonParseError::NoError || !doc.isObject() || !acceptQuestReference(obj))
            reject(QStringLiteral("Invalid or mismatched quest reference report; no activation authorized."));
        return;
    }
    if (m_mode == Mode::Plan) {
        if (error.error != QJsonParseError::NoError || !doc.isObject() || !acceptPlan(obj))
            reject(QStringLiteral("Invalid or mismatched Smart Paste plan; no write authorized."));
        return;
    }
    if (m_mode == Mode::Package) {
        if (error.error != QJsonParseError::NoError || !doc.isObject() || !acceptPackage(obj))
            reject(QStringLiteral("Invalid or mismatched Smart Copy package; nothing copied."));
        return;
    }
    if (m_mode == Mode::Preview) {
        if (error.error != QJsonParseError::NoError || !doc.isObject() || !acceptPreview(obj))
            reject(QStringLiteral("Invalid or mismatched source preview; no preview accepted."));
        return;
    }
    const auto region = obj.value("region").toObject();
    const auto selection = region.value("selection").toObject();
    const auto ready = obj.value("readyToImport");
    // Accept ONLY the read-only contract and the requested coordinates. A
    // successful exit or a stale/mismatched report is not an import approval.
    if (error.error != QJsonParseError::NoError || !doc.isObject()
        || obj.value("schema").toInt() != 1 || obj.value("phase").toString() != "read-only-scan"
        || !ready.isBool() || ready.toBool()
        || !obj.value("assets").isArray() || !obj.value("summary").isObject()
        || !region.value("counts").isObject()
        || selection.value("rect").toArray() != m_rect
        || selection.value("floors").toArray() != m_floors
        || region.value("map").toObject().value("name").toString() != m_mapName) {
        reject(QStringLiteral("Invalid or mismatched scanner report; no import authorized."));
        return;
    }
    m_report = m_stdout;
    const auto counts = region.value("counts").toObject();
    QStringList floors;
    for (const auto z : m_floors) floors << QString::number(z.toInt());
    QStringList lines{QStringLiteral("Last scan: ") + m_mapName,
        QStringLiteral("X/Y: %1,%2 → %3,%4 · Z: %5").arg(m_rect[0].toInt()).arg(m_rect[1].toInt())
            .arg(m_rect[2].toInt()).arg(m_rect[3].toInt()).arg(floors.join(", ")),
        QStringLiteral("Tiles: %1 · Items: %2 · NPC: %3 · Pokémon: %4")
            .arg(counts.value("tiles").toInt()).arg(counts.value("items").toInt())
            .arg(counts.value("npc").toInt()).arg(counts.value("monster").toInt()),
        QStringLiteral("Houses: %1 · Towns: %2 · Quest records: %3 · Teleports: %4")
            .arg(region.value("houses").toArray().size()).arg(region.value("towns").toArray().size())
            .arg(region.value("quests").toArray().size()).arg(region.value("teleports").toArray().size()),
        QStringLiteral("Item candidate status:")};
    const auto totals = obj.value("summary").toObject();
    for (auto it = totals.constBegin(); it != totals.constEnd(); ++it)
        lines << it.key() + QStringLiteral(": ") + QString::number(it.value().toInt());
    lines << QStringLiteral("Region issues: %1 · Target catalogue issues: %2")
        .arg(region.value("issues").toArray().size()).arg(obj.value("targetCatalogueIssues").toArray().size());
    lines << QStringLiteral("Candidate matches only. No assets or map imported.");
    m_summary = lines.join('\n');
    m_status = QStringLiteral("Analysis complete — not ready to import.");
    emit changed();
}
bool BbtkRegionScan::acceptPackage(const QJsonObject &obj)
{
    // Only accept the requested envelope from our trusted Python tool.
    // The Python builder checks checksum and structure before printing.
    // This UI is not a package verifier or an import authorization.
    const auto payload = obj.value("payload").toObject();
    const auto selection = payload.value("selection").toObject();
    const auto policy = payload.value("policy").toObject();
    const auto ready = payload.value("readyToImport");
    const auto counts = payload.value("counts").toObject();
    const auto source = payload.value("provenance").toObject().value("map").toObject();
    const auto assets = payload.value("assets").toArray();
    const auto checksum = obj.value("sha256").toString();
    static const QRegularExpression hex(QStringLiteral("^[0-9a-f]{64}$"));
    if (obj.value("phase").toString() != "smart-copy-package"
        || payload.value("schema").toString() != "bbtk-smart-region-package-v1"
        || !ready.isBool() || ready.toBool() || policy.value("activation").toString() != "NONE"
        || policy.value("assetMode").toString() != "REFERENCES_ONLY"
        || policy.value("sourceRights").toString() != "REVIEW_REQUIRED"
        || source.value("name").toString() != m_mapName
        || selection.value("rect").toArray() != m_rect || selection.value("floors").toArray() != m_floors
        || selection.value("anchor").toArray() != QJsonArray{m_rect[0],m_rect[1],m_floors[0]}
        || !hex.match(checksum).hasMatch() || m_stdout.trimmed().size()>12*1024*1024
        || !payload.value("sourceTiles").isArray() || !payload.value("assets").isArray()
        || !payload.value("pendingMetadata").isObject()
        || counts.value("tiles").toInt() <= 0
        || counts.value("tiles").toInt() != payload.value("sourceTiles").toArray().size()
        || counts.value("distinctItems").toInt(-1) != assets.size())
        return false;
    int unresolved = 0;
    for (const auto asset : assets) {
        const auto status = asset.toObject().value("status").toString();
        if (status == "MISSING_DEPENDENCY") ++unresolved;
        else if (status != "SOURCE_VERIFIED") return false;
    }
    m_package = m_stdout.trimmed();
    m_packageSha = checksum;
    m_summary = QStringLiteral("Smart Copy: %1 · %2 tiles · %3 items · %4 source asset references\n"
                                "Unresolved assets: %5\nSHA-256: %6\n"
                                "Inert package only. No assets embedded, no map pasted. "
                                "Copy package JSON to the OS clipboard if desired.")
        .arg(m_mapName).arg(counts.value("tiles").toInt()).arg(counts.value("items").toInt())
        .arg(assets.size()).arg(unresolved).arg(checksum);
    m_packageSummary = m_summary;
    m_status = QStringLiteral("Smart Copy package prepared — not ready to import.");
    emit changed();
    return true;
}
bool BbtkRegionScan::acceptPlan(const QJsonObject &obj)
{
    const auto ready=obj.value("readyToImport");
    const auto placement=obj.value("placement").toObject();
    const auto audit=obj.value("destinationAudit").toObject();
    const auto blockers=obj.value("blockers").toArray();
    const auto target=obj.value("target").toObject().value("map").toObject();
    const auto source=obj.value("source").toObject().value("map").toObject();
    const int total=placement.value("selectedTiles").toInt(-1);
    const int occupied=placement.value("occupiedTiles").toInt(-1);
    const int empty=placement.value("unoccupiedTilePositions").toInt(-1);
    const int unresolved=obj.value("unresolvedAssets").toInt(-1);
    const int packageTiles=QJsonDocument::fromJson(m_package).object().value("payload").toObject()
        .value("counts").toObject().value("tiles").toInt();
    static const QRegularExpression hex(QStringLiteral("^[0-9a-f]{64}$"));
    if (obj.value("schema").toInt()!=1 || obj.value("phase").toString()!="read-only-paste-plan"
        || obj.value("status").toString()!="BLOCKED" || !ready.isBool() || ready.toBool()
        || obj.value("packageSha256").toString()!=m_packageSha
        || source.value("name").toString()!=m_mapName || target.value("name").toString()!=m_targetName
        || placement.value("anchor").toArray()!=m_planAnchor
        || placement.value("rect").toArray()!=m_planRect || placement.value("floors").toArray()!=m_planFloors
        || placement.value("overlapPolicy").toString()!="EMPTY_ONLY"
        || total<=0 || total!=packageTiles || occupied<0 || occupied>total || empty!=total-occupied
        || unresolved<0 || audit.value("occupiedTiles").toInt(-1)!=occupied
        || !obj.value("assetSummary").isObject() || !obj.value("pendingMetadataCounts").isObject()
        || blockers.isEmpty() || !blockers.contains(QJsonValue(QStringLiteral("PASTE_TRANSACTION_NOT_IMPLEMENTED")))
        || !hex.match(obj.value("planSha256").toString()).hasMatch()
        || m_stdout.trimmed().size()>12*1024*1024)
        return false;
    QStringList floors;
    for (const auto z:m_planFloors) floors<<QString::number(z.toInt());
    QStringList lines{QStringLiteral("Smart Paste Preview — %1 (saved disk map)").arg(m_targetName),
        QStringLiteral("Anchor: %1,%2,Z%3 · floors %4")
            .arg(m_planAnchor[0].toInt()).arg(m_planAnchor[1].toInt()).arg(m_planAnchor[2].toInt()).arg(floors.join(", ")),
        QStringLiteral("Footprint: %1 × %2 cells")
            .arg(m_planRect[2].toInt()-m_planRect[0].toInt()+1).arg(m_planRect[3].toInt()-m_planRect[1].toInt()+1),
        QStringLiteral("Selected tiles: %1 · occupied: %2 · unoccupied: %3").arg(total).arg(occupied).arg(empty),
        QStringLiteral("Existing tiles in unselected holes: %1").arg(placement.value("existingTilesInUnselectedHoles").toInt()),
        QStringLiteral("Asset dependencies requiring resolution: %1").arg(unresolved)};
    const auto assetSummary=obj.value("assetSummary").toObject();
    for (auto it=assetSummary.constBegin();it!=assetSummary.constEnd();++it)
        lines<<it.key()+QStringLiteral(": ")+QString::number(it.value().toInt());
    for (const auto key:{"actorOverlaps","spawnEnvelopeWarnings","townWaypointOverlaps","globalIdCollisionEvidence","opaqueTargetObjects"}) {
        const auto value=audit.value(key).toObject().value("count");
        if (!value.isDouble() || value.toInt(-1)<0) return false;
        lines<<QString::fromLatin1(key)+QStringLiteral(": ")+QString::number(value.toInt());
    }
    const auto metadata=obj.value("pendingMetadataCounts").toObject();
    lines<<QStringLiteral("Pending metadata:");
    for (auto it=metadata.constBegin();it!=metadata.constEnd();++it)
        lines<<it.key()+QStringLiteral(": ")+QString::number(it.value().toInt());
    // Display bounded samples so the owner can locate conflicts; full JSON
    // remains available. No target map object or runtime mutation occurs.
    const auto samples=audit.value("tileOverlaps").toObject().value("samples").toArray();
    if (!samples.isEmpty()) lines<<QStringLiteral("Example occupied tiles:");
    for (int i=0;i<std::min(8,int(samples.size()));++i) {
        const auto p=samples[i].toObject().value("position").toArray();
        if (p.size()==3) lines<<QStringLiteral("  X%1 Y%2 Z%3").arg(p[0].toInt()).arg(p[1].toInt()).arg(p[2].toInt());
    }
    lines<<QStringLiteral("BLOCKED — no paste allowed:");
    for (const auto blocker:blockers) {
        if (!blocker.isString()) return false;
        lines<<QStringLiteral("• ")+blocker.toString();
    }
    lines<<QStringLiteral("Preview is not a walkability or runtime test. Nothing written.");
    m_report=m_stdout;
    m_summary=lines.join('\n');
    m_geometryPlan=obj;
    m_status=canStageGeometry() ? QStringLiteral("Live paste blocked. Disposable geometry candidate may be staged after confirmation.")
        : QStringLiteral("Destination plan complete — BLOCKED, no map written.");
    emit changed();
    return true;
}
namespace {
QString questPosition(const QJsonArray &pos)
{
    if (pos.size()!=3) return {};
    return QStringLiteral("X%1 Y%2 Z%3").arg(pos[0].toInt()).arg(pos[1].toInt()).arg(pos[2].toInt());
}
bool questNumber(const QJsonValue &v,int max,int &out)
{
    if (!v.isDouble()) return false;
    const double n=v.toDouble();
    if (!std::isfinite(n) || n<0 || n>max || std::floor(n)!=n) return false;
    out=int(n);
    return true;
}
bool questPosValid(const QJsonArray &p)
{
    int n;
    return p.size()==3 && questNumber(p[0],65535,n) && questNumber(p[1],65535,n) && questNumber(p[2],15,n);
}
bool questDetailsValid(const QJsonValue &v)
{
    if (!v.isObject()) return false;
    const auto object=v.toObject();
    int count;
    const auto samples=object.value("samples");
    return questNumber(object.value("count"),2147483647,count) && samples.isArray()
        && samples.toArray().size()<=32 && samples.toArray().size()<=count
        && object.value("truncated").isBool()
        && object.value("truncated").toBool()==(count>samples.toArray().size());
}
QStringList stringValues(const QJsonArray &values)
{
    QStringList result;
    for (const auto v:values) result<<v.toString();
    return result;
}
}
bool BbtkRegionScan::acceptZoneReview(const QJsonObject &obj)
{
    static const QRegularExpression hash(QStringLiteral("^[0-9a-f]{64}$"));
    const auto ready=obj.value("readyToActivate"),draft=obj.value("draft");
    const auto map=obj.value("map").toObject(),selection=obj.value("selection").toObject();
    const auto head=obj.value("legacyHeader").toObject(),counts=obj.value("counts").toObject();
    const auto runs=obj.value("runs").toArray(),perFloor=obj.value("floorCounts").toArray();
    const auto brush=m_zoneRequest.value("brushRuns").toArray();
    const bool painted=!brush.isEmpty();
    if((painted&&selection.value("brushRuns")!=brush)||(!painted&&selection.contains("brushRuns")))return false;
    if(m_stdout.trimmed().size()>4*1024*1024 || obj.value("schema").toInt()!=1
       || obj.value("phase").toString()!=(m_zoneKind.isEmpty()?"zone-inspection":"zone-draft-review")
       || !ready.isBool() || ready.toBool()
       || selection.value("rect")!=m_rect || selection.value("floors")!=m_floors
       || map.value("map").toObject().value("name").toString()!=m_targetName
       || !hash.match(map.value("map").toObject().value("sha256").toString()).hasMatch()
       || !map.value("sidecars").isObject() || !hash.match(obj.value("reviewSha256").toString()).hasMatch()
       || !obj.value("runs").isArray() || !obj.value("floorCounts").isArray()
       || perFloor.size()!=m_floors.size() || !obj.value("pending").isArray()
       || !obj.value("pending").toArray().contains(QJsonValue(QStringLiteral("ZONE_WRITER_NOT_IMPLEMENTED"))))
        return false;
    int width,height,version,n;
    if(!questNumber(head.value("width"),65535,width)||!questNumber(head.value("height"),65535,height)
       ||!questNumber(head.value("version"),3,version)||width<=m_rect[2].toInt()||height<=m_rect[3].toInt())return false;
    const auto sidecars=map.value("sidecars").toObject();
    for(auto it=sidecars.constBegin();it!=sidecars.constEnd();++it){
        const auto row=it.value().toObject();
        if((it.key()!="spawn"&&it.key()!="house")||row.value("name").toString().isEmpty()
           ||!hash.match(row.value("sha256").toString()).hasMatch())return false;
    }
    if(m_zoneKind.isEmpty()){
        if(!draft.isNull())return false;
    }else{
        const auto row=draft.toObject();
        const auto policy=m_zoneKind=="protection"?"LEGACY_PZ_BIT_ONLY":m_zoneKind=="arena"?"CUSTOM_ARENA_REFERENCE_ONLY":"BLOCK_FLY_LANDING_ONLY";
        if(row.size()!=6||row.value("schema").toString()!="bbtk-zone-draft-v1"||row.value("activation").toString()!="NONE"
           ||row.value("key").toString()!=QStringLiteral("bbtk.zone.")+m_zoneKey||row.value("kind").toString()!=m_zoneKind
           ||row.value("operation").toString()!=m_zoneOperation||row.value("policy").toString()!=policy)return false;
    }
    const int x0=m_rect[0].toInt(),y0=m_rect[1].toInt(),xEnd=m_rect[2].toInt(),yEnd=m_rect[3].toInt();
    // The requested intervals define the exact coverage. A returned run may
    // split an interval by evidence, but may never cross a painted gap.
    QJsonArray expected=brush;
    if(!painted)for(const auto &z:m_floors)for(int y=y0;y<=yEnd;++y)
        expected.append(QJsonArray{z,y,x0,xEnd});
    int total=0;
    for(const auto &v:expected){const auto a=v.toArray();total+=a[3].toInt()-a[2].toInt()+1;}
    if(runs.isEmpty()||runs.size()>total||expected.isEmpty())return false;
    using Counts=QMap<QString,int>;
    const auto toJson=[](const Counts &values){
        QJsonObject result;
        for(auto it=values.constBegin();it!=values.constEnd();++it)result.insert(it.key(),it.value());
        return result;
    };
    Counts states,decisions,blockers,floorStates;
    qsizetype fi=0,ei=0;
    int x=expected[0].toArray()[2].toInt(),present=0,blocked=0;
    const QStringList known{"PLAIN","PROTECTION","UNSUPPORTED_TILE_FLAGS_OR_ATTRIBUTES","HOUSE_TILE_REVIEW","OPAQUE_TILE","OPAQUE_ITEM","EMPTY_TILE","MISSING"};
    for(const auto &value:runs){
        const auto row=value.toObject();
        int z,ry,rx1,rx2;
        if(fi>=m_floors.size()||ei>=expected.size())return false;
        const auto interval=expected[ei].toArray();
        if(row.size()!=9 || !questNumber(row.value("z"),15,z)
           ||!questNumber(row.value("y"),65535,ry)||!questNumber(row.value("x1"),65535,rx1)
           ||!questNumber(row.value("x2"),65535,rx2)||z!=m_floors[fi].toInt()||z!=interval[0].toInt()
           ||ry!=interval[1].toInt()||rx1!=x||rx2<rx1||rx2>interval[3].toInt())return false;
        const auto state=row.value("state").toString();
        const auto flags=row.value("flags"),pz=row.value("nativePzBit");
        if(!known.contains(state))return false;
        bool isPz=false;
        if(state=="MISSING"||state=="OPAQUE_TILE"){
            if(!flags.isNull()||!pz.isNull())return false;
        }else{
            const double flag=flags.toDouble(-1);
            if(!flags.isDouble()||!std::isfinite(flag)||flag<0||flag>4294967295.0||std::floor(flag)!=flag||!pz.isBool())return false;
            const auto bits=quint32(flag);isPz=(bits&1u)!=0;
            if(pz.toBool()!=isPz||(state=="PLAIN"&&bits!=0)||(state=="PROTECTION"&&bits!=1)
               ||((bits&~1u)!=0 && state!="UNSUPPORTED_TILE_FLAGS_OR_ATTRIBUTES"))return false;
        }
        QString want,block;
        if(m_zoneKind.isEmpty())want="INSPECT_ONLY";
        else if(m_zoneKind=="no-landing"&&state=="MISSING")want="OVERLAY_VOID";
        else if(state!="PLAIN"&&state!="PROTECTION"){want="BLOCKED";block=state;}
        else if(m_zoneKind=="protection"){
            const bool add=m_zoneOperation=="add";
            want=isPz==add?"UNCHANGED":add?"SET_PZ_BIT":"CLEAR_PZ_BIT";
        }else if(m_zoneKind=="arena"&&isPz){want="BLOCKED";block="ARENA_CONFLICTS_WITH_NATIVE_PZ";}
        else want="OVERLAY_CANDIDATE";
        if(row.value("decision").toString()!=want
           ||(block.isEmpty()?!row.value("blocker").isNull():row.value("blocker").toString()!=block))return false;
        const int length=rx2-rx1+1;
        states[state]+=length;floorStates[state]+=length;decisions[want]+=length;
        if(state!="MISSING")present+=length;
        if(!block.isEmpty()){blockers[block]+=length;blocked+=length;}
        x=rx2+1;
        if(x>interval[3].toInt()){
            ++ei;
            if(ei>=expected.size()||expected[ei].toArray()[0].toInt()!=z){
                const auto floor=perFloor[fi].toObject();
                if(floor.value("z").toInt(-1)!=z || floor.value("counts")!=toJson(floorStates))return false;
                floorStates.clear();++fi;
            }
            if(ei<expected.size())x=expected[ei].toArray()[2].toInt();
        }
    }
    if(fi!=m_floors.size()||ei!=expected.size()
       ||!questNumber(counts.value("cells"),65536,n)||n!=total
       ||!questNumber(counts.value("presentTiles"),65536,n)||n!=present
       ||counts.value("states")!=toJson(states)||counts.value("decisions")!=toJson(decisions)
       ||obj.value("blockingTiles")!=toJson(blockers))return false;
    const auto evidence=obj.value("blockerEvidence").toObject();
    const auto samples=evidence.value("samples").toArray();
    if(!questNumber(evidence.value("count"),65536,n)||n!=blocked||!evidence.value("samples").isArray()
       ||samples.size()!=std::min(blocked,256)||!evidence.value("truncated").isBool()
       ||evidence.value("truncated").toBool()!=(blocked>samples.size()))return false;
    m_zoneReport=obj;m_report=m_stdout;
    m_summary=QStringLiteral("Zone review: %1 cells · %2 present · %3 blocked\n%4\nRead-only; no zone activated.")
        .arg(total).arg(present).arg(blocked).arg(obj.value("reviewSha256").toString());
    m_status=QStringLiteral("Zone evidence ready — draft only, no map or gameplay changes.");
    emit changed();return true;
}
bool BbtkRegionScan::acceptBuilderChoices(const QJsonObject &obj)
{
    static const QRegularExpression hash(QStringLiteral("^[0-9a-f]{64}$"));
    static const QRegularExpression itemKey(QStringLiteral("^[1-9][0-9]{0,4}$"));
    const auto ready=obj.value("readyToActivate");
    const auto map=obj.value("map").toObject();
    const auto evidence=map.value("map").toObject();
    const auto catalogue=obj.value("catalogue").toObject();
    const auto species=catalogue.value("species").toObject(),items=catalogue.value("items").toObject();
    const auto npcs=obj.value("npc").toArray();
    int omitted;
    if (obj.value("schema").toInt()!=1 || obj.value("phase").toString()!="quest-builder-choices"
        || !ready.isBool() || ready.toBool() || evidence.value("name").toString()!=m_targetName
        || !hash.match(evidence.value("sha256").toString()).hasMatch()
        || !map.value("sidecars").isObject()
        || !hash.match(obj.value("catalogueSha256").toString()).hasMatch()
        || !catalogue.value("species").isObject() || species.isEmpty() || species.size()>10000
        || !catalogue.value("items").isObject() || items.isEmpty() || items.size()>65535
        || !obj.value("npc").isArray() || npcs.size()>20000
        || !questNumber(obj.value("omittedNpcPlacements"),2147483647,omitted)
        || m_stdout.trimmed().size()>4*1024*1024) return false;
    const auto sidecars=map.value("sidecars").toObject();
    for (auto it=sidecars.constBegin();it!=sidecars.constEnd();++it)
        if (!it.value().isObject() || it.value().toObject().value("name").toString().isEmpty()
            || !hash.match(it.value().toObject().value("sha256").toString()).hasMatch()) return false;
    for (auto it=species.constBegin();it!=species.constEnd();++it)
        if (it.key().isEmpty() || it.key().size()>128 || !it.value().isString()
            || it.value().toString().trimmed().isEmpty() || it.value().toString().size()>128) return false;
    for (auto it=items.constBegin();it!=items.constEnd();++it) {
        const auto row=it.value().toObject();
        if (!itemKey.match(it.key()).hasMatch() || it.key().toInt()>65535
            || row.value("name").toString().trimmed().isEmpty() || row.value("name").toString().size()>128
            || !row.value("kind").isString()) return false;
    }
    QSet<QString> positions;
    for (const auto value:npcs) {
        const auto row=value.toObject();
        const auto pos=row.value("position").toArray();
        const auto key=questPosition(pos);
        const auto name=row.value("npcName").toString();
        if (!questPosValid(pos) || name.trimmed().isEmpty() || name.size()>128 || positions.contains(key))
            return false;
        positions.insert(key);
    }
    m_builderChoices=obj;
    m_summary=QStringLiteral("Quest Builder choices: %1 NPC anchors · %2 base species · %3 base items · %4 omitted NPC placements.")
        .arg(npcs.size()).arg(species.size()).arg(items.size()).arg(omitted);
    m_status=QStringLiteral("Choices loaded from saved map. Draft only.");
    emit changed();
    return true;
}
bool BbtkRegionScan::acceptBuilderReview(const QJsonObject &obj)
{
    static const QRegularExpression hash(QStringLiteral("^[0-9a-f]{64}$"));
    const auto ready=obj.value("readyToActivate");
    const auto quests=m_builderSubmitted.value("quests").toArray();
    const auto reviews=obj.value("reviews").toArray();
    if (obj.value("schema").toInt()!=1 || obj.value("phase").toString()!="quest-builder-draft-review"
        || !ready.isBool() || ready.toBool() || m_builderSubmitted.isEmpty()
        || obj.value("draft").toObject()!=m_builderSubmitted
        || obj.value("map")!=m_builderChoices.value("map")
        || obj.value("catalogueSha256")!=m_builderChoices.value("catalogueSha256")
        || !hash.match(obj.value("draftSha256").toString()).hasMatch()
        || !hash.match(obj.value("reviewSha256").toString()).hasMatch()
        || !obj.value("reviews").isArray() || quests.isEmpty() || quests.size()>32
        || reviews.size()!=quests.size() || m_stdout.trimmed().size()>4*1024*1024)
        return false;
    QStringList lines{QStringLiteral("DRAFT ONLY — NOT AN ACTIVE QUEST")};
    int objectiveCount=0,missing=0;
    for (qsizetype i=0;i<quests.size();++i) {
        const auto q=quests[i].toObject(), row=reviews[i].toObject();
        if (row.value("key")!=q.value("key") || row.value("title")!=q.value("title")
            || row.value("status").toString()!="DRAFT_ONLY" || !row.value("blockers").isArray()
            || !row.value("blockers").toArray().contains(QJsonValue(QStringLiteral("QUEST_RUNTIME_NOT_IMPLEMENTED"))))
            return false;
        lines<<QStringLiteral("\n")+q.value("title").toString();
        for (const auto k:{"start","turnIn"}) {
            const auto anchor=row.value(k).toObject(), requested=q.value(k).toObject();
            if (anchor.value("npcName")!=requested.value("npcName") || anchor.value("position")!=requested.value("position")
                || !questPosValid(anchor.value("position").toArray()) || !anchor.value("blockers").isArray()) return false;
            const auto flags=anchor.value("blockers").toArray();
            if (!flags.isEmpty()) ++missing;
            lines<<QString::fromLatin1(k)+QStringLiteral(": ")+anchor.value("npcName").toString()
                +QStringLiteral(" · ")+questPosition(anchor.value("position").toArray());
            lines<<(flags.isEmpty()?QStringLiteral("  Saved placement found; runtime interaction still unverified.")
                                   :QStringLiteral("  ")+stringValues(flags).join(", "));
        }
        const auto steps=row.value("objectives").toArray(), desired=q.value("objectives").toArray();
        if (!row.value("objectives").isArray() || steps.isEmpty() || steps.size()>16 || steps.size()!=desired.size())
            return false;
        for (qsizetype j=0;j<steps.size();++j) {
            const auto step=steps[j].toObject(), goal=desired[j].toObject();
            if (step.value("key")!=goal.value("key") || step.value("type")!=goal.value("type")
                || !step.value("blockers").isArray() || !step.value("evidence").isObject()) return false;
            ++objectiveCount;
            lines<<QStringLiteral("%1. %2 · %3").arg(j+1).arg(step.value("type").toString(),step.value("key").toString());
            const auto evidence=step.value("evidence").toObject();
            if (evidence.contains("matchingSourceNamePlacements"))
                lines<<QStringLiteral("  Matching wild placements: %1 · explicit level candidates: %2")
                    .arg(evidence.value("matchingSourceNamePlacements").toInt()).arg(evidence.value("explicitLevelRangeCandidates").toInt());
            if (evidence.contains("entryTilePresent"))
                lines<<QStringLiteral("  Arena entry tile: ")+(evidence.value("entryTilePresent").toBool()?QStringLiteral("present"):QStringLiteral("missing"));
            lines<<stringValues(step.value("blockers").toArray()).join(", ");
        }
        lines<<stringValues(row.value("blockers").toArray()).join("\n");
    }
    const auto counts=obj.value("counts").toObject();
    if (counts.value("quests").toInt(-1)!=quests.size()
        || counts.value("objectives").toInt(-1)!=objectiveCount || counts.value("missingNpcAnchors").toInt(-1)!=missing)
        return false;
    m_builderReviewed=m_builderSubmitted;
    m_builderSubmitted=QJsonObject{};
    m_report=m_stdout;
    m_builderDetail=lines.join('\n').left(65536);
    m_summary=QStringLiteral("Draft validated: %1 quest(s), %2 objective(s), %3 missing NPC anchors. Runtime and route QA still required.")
        .arg(quests.size()).arg(objectiveCount).arg(missing);
    m_status=QStringLiteral("Quest draft reviewed — NOT activated.");
    emit changed();
    return true;
}
bool BbtkRegionScan::matchesBuilderDraft(const QString &draftJson) const
{
    if (busy() || m_builderReviewed.isEmpty() || draftJson.toUtf8().size()>1024*1024) return false;
    QJsonParseError error;
    const auto doc=QJsonDocument::fromJson(draftJson.toUtf8(),&error);
    return error.error==QJsonParseError::NoError && doc.isObject() && doc.object()==m_builderReviewed;
}
bool BbtkRegionScan::currentBuilderDraft(const QString &draftJson) const
{
    return hasBuilderReview() && matchesBuilderDraft(draftJson);
}
bool BbtkRegionScan::acceptBuilderExport(const QJsonObject &obj)
{
    static const QRegularExpression hash(QStringLiteral("^[0-9a-f]{64}$"));
    const auto schema=QStringLiteral("bbtk-quest-candidate-envelope-v1");
    const auto raw=obj.value("payloadJson").toString().toUtf8();
    const auto sha=obj.value("payloadSha256").toString();
    if (obj.size()!=3 || obj.value("schema").toString()!=schema || !obj.value("payloadJson").isString()
        || raw.isEmpty() || m_stdout.trimmed().size()>4*1024*1024
        || !hash.match(sha).hasMatch()
        || QString::fromLatin1(QCryptographicHash::hash(raw,QCryptographicHash::Sha256).toHex())!=sha
        || m_builderExportReview.isEmpty() || m_builderReviewed.isEmpty()) return false;
    QJsonParseError error;
    const auto decoded=QJsonDocument::fromJson(raw,&error);
    const auto p=decoded.object(),runtime=p.value("runtime").toObject();
    const auto ready=p.value("readyToActivate");
    const auto quests=m_builderReviewed.value("quests").toArray();
    const auto bindings=p.value("bindings").toArray();
    if (error.error!=QJsonParseError::NoError || !decoded.isObject()
        || p.value("schema").toString()!=schema || p.value("status").toString()!="TEST_ONLY"
        || !ready.isBool() || ready.toBool()
        || p.value("source")!=m_builderExportReview.value("map")
        || p.value("reviewSha256")!=m_builderExportReview.value("reviewSha256")
        || p.value("draftSha256")!=m_builderExportReview.value("draftSha256")
        || p.value("catalogueSha256")!=m_builderExportReview.value("catalogueSha256")
        || p.value("source")!=m_builderChoices.value("map")
        || !p.value("pending").isArray()
        || !p.value("pending").toArray().contains(QJsonValue(QStringLiteral("TEST_BUILD_ADMISSION")))
        || runtime.size()!=3 || runtime.value("schema").toString()!="bbtk-custom-quests-runtime-v1"
        || runtime.value("activation").toString()!="REVIEWED_CANDIDATE"
        || runtime.value("quests")!=m_builderReviewed.value("quests")
        || !p.value("bindings").isArray() || quests.isEmpty() || bindings.size()!=quests.size())
        return false;
    for (const auto field:{"worldSha256","baseDataSha256","baseItemsSha256"})
        if (!hash.match(p.value(field).toString()).hasMatch()) return false;
    for (qsizetype i=0;i<quests.size();++i) {
        const auto quest=quests[i].toObject(),binding=bindings[i].toObject();
        const auto anchors=binding.value("anchors").toObject();
        if (binding.value("key")!=quest.value("key") || anchors.size()!=2) return false;
        for (const auto field:{"start","turnIn"}) {
            const auto expected=quest.value(field).toObject(),actual=anchors.value(field).toObject();
            if (actual.size()!=3 || !actual.value("id").isString() || actual.value("id").toString().isEmpty()
                || actual.value("npcName")!=expected.value("npcName")
                || actual.value("position")!=expected.value("position")) return false;
        }
        const auto steps=binding.value("objectives").toArray(),desired=quest.value("objectives").toArray();
        if (!binding.value("objectives").isArray() || steps.size()!=desired.size()) return false;
        for (qsizetype j=0;j<steps.size();++j) {
            const auto step=steps[j].toObject(),goal=desired[j].toObject();
            if (step.value("key")!=goal.value("key") || step.value("type")!=goal.value("type")) return false;
            if (goal.value("type").toString()=="hunt" || goal.value("type").toString()=="catch") {
                int count;
                if (!questNumber(step.value("exportedPlacementCount"),2147483647,count) || count<=0) return false;
            } else if (goal.value("type").toString()=="boss" && step.value("entry")!=goal.value("entry")) return false;
        }
    }
    m_builderCandidate=m_stdout.trimmed();
    m_builderCandidateSha=sha;
    m_report=m_builderCandidate;
    m_summary=QStringLiteral("Test-only quest candidate: %1 quest(s)\nPayload SHA-256: %2\nNo build, map or save changed.")
        .arg(quests.size()).arg(sha);
    m_status=QStringLiteral("Quest package exported — NOT activated. Save to a separate scratch folder.");
    emit changed();
    return true;
}
bool BbtkRegionScan::currentBuilderCandidate(const QString &draftJson) const
{
    return hasBuilderCandidate() && matchesBuilderDraft(draftJson);
}
bool BbtkRegionScan::copyBuilderCandidate(const QString &draftJson) const
{
    return currentBuilderCandidate(draftJson) && copyResult(m_builderCandidate);
}
QString BbtkRegionScan::saveBuilderCandidate(const QString &draftJson,const QString &folder) const
{
    if (!currentBuilderCandidate(draftJson) || m_builderInputs.size()!=4) return {};
    const auto path=localPath(folder);
    if (!QDir::isAbsolutePath(path)) return {};
    const auto dir=QDir(path).canonicalPath();
    if (dir.isEmpty() || !QFileInfo(dir).isDir()) return {};
    // Disallow the checkout, map directory, their ancestors and descendants.
    // On Windows also compare case-insensitively. Only a newly created file
    // in an operator-selected scratch folder can be committed.
    const auto fold=[](QString p){
#ifdef Q_OS_WIN
        return QDir::cleanPath(QDir::fromNativeSeparators(p)).toCaseFolded();
#else
        return QDir::cleanPath(p);
#endif
    };
    const auto a=fold(dir);
    const auto overlap=[&](const QString &other){
        const auto b=fold(other);
        const auto beneath=[](const QString &x,const QString &y){return x==y||x.startsWith(y.endsWith('/')?y:y+'/');};
        return beneath(a,b)||beneath(b,a);
    };
    if (overlap(m_builderInputs[0]) || overlap(QFileInfo(m_builderInputs[3]).absolutePath())) return {};
    const auto name=QStringLiteral("quest-candidate-%1.json").arg(m_builderCandidateSha);
    const auto final=QDir(dir).filePath(name);
    if (QFileInfo::exists(final)||QFileInfo(final).isSymLink()) return {};
    QTemporaryFile temporary(QDir(dir).filePath(".bbtk-quest-candidate-XXXXXX.tmp"));
    if (!temporary.open() || temporary.write(m_builderCandidate)!=m_builderCandidate.size() || !temporary.flush()) return {};
    temporary.close();
    // QFile rename refuses an existing destination; unlike QSaveFile this
    // cannot replace an earlier approved package. Keep autoRemove on error.
    if (!temporary.rename(final)) return {};
    temporary.setAutoRemove(false);
    return final;
}
bool BbtkRegionScan::copyBuilderDraft(const QString &draftJson) const
{
    return currentBuilderDraft(draftJson) && copyResult(QJsonDocument(m_builderReviewed).toJson(QJsonDocument::Indented));
}
bool BbtkRegionScan::acceptQuestReference(const QJsonObject &obj)
{
    const auto payload=QJsonDocument::fromJson(m_package).object().value("payload").toObject();
    const auto pending=payload.value("pendingMetadata").toObject().value("quests");
    const auto ready=obj.value("readyToImport");
    const auto rows=obj.value("references").toArray();
    const auto counts=obj.value("counts").toObject();
    static const QRegularExpression hex(QStringLiteral("^[0-9a-f]{64}$"));
    static const QRegularExpression identity(QStringLiteral("^qref-[0-9a-f]{24}$"));
    if (obj.value("schema").toInt()!=1 || obj.value("phase").toString()!="quest-reference-library"
        || !ready.isBool() || ready.toBool() || obj.value("packageSha256").toString()!=m_packageSha
        || obj.value("source")!=payload.value("provenance")
        || obj.value("target").toObject().value("map").toObject().value("name").toString()!=m_targetName
        || obj.value("anchor").toArray()!=m_planAnchor
        || !pending.isArray() || !obj.value("references").isArray() || rows.size()>4096
        || rows.size()!=pending.toArray().size() || counts.value("references").toInt(-1)!=rows.size()
        || !obj.value("sourceRegistry").isObject() || !obj.value("targetRegistry").isObject()
        || !hex.match(obj.value("referenceSha256").toString()).hasMatch()
        || !hex.match(obj.value("pastePlanSha256").toString()).hasMatch()
        || m_stdout.trimmed().size()>12*1024*1024)
        return false;
    QSet<QString> ids;
    QStringList searchable;
    const auto origin=payload.value("selection").toObject().value("anchor").toArray();
    const auto evidence=pending.toArray();
    if (!questPosValid(origin) || !questPosValid(m_planAnchor)) return false;
    int flagged=0;
    for (qsizetype i=0;i<rows.size();++i) {
        const auto row=rows[i].toObject();
        const auto src=evidence[i].toObject();
        const auto id=row.value("referenceId").toString();
        const auto pos=row.value("sourcePosition").toArray(), dest=row.value("candidatePosition").toArray();
        const auto slot=row.value("slot").toArray();
        int aid,uid,sid;
        if (!identity.match(id).hasMatch() || ids.contains(id)
            || !questPosValid(pos) || !questPosValid(dest) || slot.isEmpty()
            || row.value("sourcePosition")!=src.value("position") || row.value("slot")!=src.value("slot")
            || row.value("sourceUid")!=src.value("uid") || row.value("sourceAid")!=src.value("aid")
            || row.value("sourceServerId")!=src.value("serverId")
            || !questNumber(row.value("sourceUid"),65535,uid) || !questNumber(row.value("sourceAid"),65535,aid)
            || !questNumber(row.value("sourceServerId"),65535,sid) || sid==0 || (!aid && !uid)
            || row.value("activation").toString()!="NONE" || row.value("status").toString()!="REFERENCE_ONLY"
            || !row.value("conditions").isNull() || !row.value("rewards").isNull()
            || !row.value("blockers").isArray() || row.value("blockers").toArray().isEmpty()
            || !questDetailsValid(row.value("sourceActions")) || !questDetailsValid(row.value("targetActions"))
            || !questDetailsValid(row.value("questJournal")))
            return false;
        for (int k=0;k<3;++k)
            if (dest[k].toInt()!=pos[k].toInt()+m_planAnchor[k].toInt()-origin[k].toInt()) return false;
        for (const auto v:slot) {
            int n;
            if (!questNumber(v,2147483647,n)) return false;
        }
        for (const auto k:{"UID","AID"})
            if (!questDetailsValid(row.value("sourceOccurrences").toObject().value(k))
                || !questDetailsValid(row.value("targetCollisions").toObject().value(k))) return false;
        for (const auto blocker:row.value("blockers").toArray())
            if (!blocker.isString()) return false;
        if (!row.value("blockers").toArray().contains(QJsonValue(QStringLiteral("MANUAL_GAMEPLAY_REVIEW_REQUIRED"))))
            return false;
        ids.insert(id);
        const auto collisions=row.value("targetCollisions").toObject();
        if (collisions.value("UID").toObject().value("count").toInt()>0
            || collisions.value("AID").toObject().value("count").toInt()>0
            || row.value("sourceOccurrences").toObject().value("UID").toObject().value("count").toInt()>1
            || row.value("targetActions").toObject().value("count").toInt()>0) ++flagged;
        // Compact searchable index only; detailed source evidence stays in
        // the bounded JSON report. All strings are displayed as plain text.
        QStringList words{id,QString::number(uid),QString::number(aid),QString::number(sid),
                          questPosition(pos),questPosition(dest),stringValues(row.value("blockers").toArray()).join(' ')};
        for (const auto mission:row.value("questJournal").toObject().value("samples").toArray()) {
            const auto m=mission.toObject();
            words<<m.value("group").toString()<<m.value("mission").toString();
        }
        for (const auto action:row.value("sourceActions").toObject().value("samples").toArray())
            words<<action.toObject().value("handler").toObject().value("path").toString();
        searchable<<words.join(' ').toCaseFolded();
    }
    m_questRows=rows;
    m_questSearch=searchable;
    m_report=m_stdout;
    const auto sourceRegistry=obj.value("sourceRegistry").toObject();
    const auto targetRegistry=obj.value("targetRegistry").toObject();
    m_summary=QStringLiteral("Quest references: %1 · ID conflicts/reuse: %2\n"
        "Source actions: %3 · Quest journal: %4 · Target actions: %5\n"
        "Reference-only. No quest activated, no script imported. Open Quest Reference Manager or copy the full JSON report.")
        .arg(rows.size()).arg(flagged)
        .arg(sourceRegistry.value("actionsAvailable").toBool()?"available":"missing/not provided")
        .arg(sourceRegistry.value("questsAvailable").toBool()?"available":"missing/not provided")
        .arg(targetRegistry.value("actionsAvailable").toBool()?"available":"missing/not provided");
    m_status=QStringLiteral("Quest reference report complete — read-only.");
    emit changed();
    return true;
}
QVariantList BbtkRegionScan::findQuestReferences(const QString &query,const QString &kind) const
{
    QVariantList result;
    if (busy() || !hasQuestReport()) return result;
    const auto search=query.trimmed().toCaseFolded();
    const auto selector=kind.toCaseFolded();
    static const QRegularExpression exact(QStringLiteral("^(uid|aid|sid):\\s*([0-9]{1,5})$"));
    const auto match=exact.match(search);
    for (qsizetype i=0;i<m_questRows.size();++i) {
        const auto row=m_questRows[i].toObject();
        const int uid=row.value("sourceUid").toInt(), aid=row.value("sourceAid").toInt(), sid=row.value("sourceServerId").toInt();
        const auto target=row.value("targetCollisions").toObject();
        const int uidHits=target.value("UID").toObject().value("count").toInt();
        const int aidHits=target.value("AID").toObject().value("count").toInt();
        const bool conflict=uidHits>0 || aidHits>0
            || row.value("sourceOccurrences").toObject().value("UID").toObject().value("count").toInt()>1
            || row.value("targetActions").toObject().value("count").toInt()>0;
        if ((selector=="uid" && uid==0) || (selector=="aid" && aid==0) || (selector=="conflicts" && !conflict)) continue;
        if (match.hasMatch()) {
            const int wanted=match.captured(2).toInt();
            const auto k=match.captured(1);
            if (wanted==0 || (k=="uid"?uid:k=="aid"?aid:sid)!=wanted) continue;
        } else if (!search.isEmpty() && !m_questSearch.at(i).contains(search)) continue;
        QString name;
        const auto missions=row.value("questJournal").toObject().value("samples").toArray();
        if (!missions.isEmpty()) {
            const auto mission=missions[0].toObject();
            name=mission.value("group").toString();
            if (!mission.value("mission").toString().isEmpty()) name+=QStringLiteral(" / ")+mission.value("mission").toString();
        }
        if (name.trimmed().isEmpty()) name=QStringLiteral("Unidentified quest object");
        // A compact list model, not full JSON for every delegate.
        result.append(QVariantMap{{"id",row.value("referenceId").toString()},{"name",name},
            {"ids",QStringLiteral("UID %1 · AID %2 · SID %3").arg(uid).arg(aid).arg(sid)},
            {"location",questPosition(row.value("sourcePosition").toArray())+QStringLiteral(" → ")+questPosition(row.value("candidatePosition").toArray())},
            {"conflict",conflict}});
    }
    return result;
}
QJsonObject BbtkRegionScan::questRow(const QString &id) const
{
    if (busy() || !hasQuestReport()) return {};
    for (const auto row:m_questRows)
        if (row.toObject().value("referenceId").toString()==id) return row.toObject();
    return {};
}
QString BbtkRegionScan::questDetail(const QString &id) const
{
    const auto row=questRow(id);
    if (row.isEmpty()) return {};
    QStringList lines{QStringLiteral("REFERENCE ONLY — NOT AN ACTIVE QUEST"),
        QStringLiteral("Source: %1 · Candidate: %2").arg(questPosition(row.value("sourcePosition").toArray()),
                                                          questPosition(row.value("candidatePosition").toArray())),
        QStringLiteral("UID %1 · AID %2 · Server item %3").arg(row.value("sourceUid").toInt()).arg(row.value("sourceAid").toInt()).arg(row.value("sourceServerId").toInt()),
        QStringLiteral("Object slot: ")+QString::fromUtf8(QJsonDocument(row.value("slot").toArray()).toJson(QJsonDocument::Compact)),
        QStringLiteral("Conditions/rewards: not verified"),
        QStringLiteral("\nReview flags:")};
    lines<<stringValues(row.value("blockers").toArray());
    for (const auto key:{"UID","AID"}) {
        const auto src=row.value("sourceOccurrences").toObject().value(key).toObject();
        const auto dst=row.value("targetCollisions").toObject().value(key).toObject();
        lines<<QStringLiteral("\n%1 occurrences: source %2 · target %3").arg(QString::fromLatin1(key)).arg(src.value("count").toInt()).arg(dst.value("count").toInt());
        for (const auto location:dst.value("samples").toArray()) lines<<QStringLiteral("  Target: ")+questPosition(location.toObject().value("position").toArray());
        if (dst.value("truncated").toBool()) lines<<QStringLiteral("  More matches omitted from samples.");
    }
    const auto actions=row.value("sourceActions").toObject();
    lines<<QStringLiteral("\nSource actions: %1").arg(actions.value("count").toInt());
    for (const auto value:actions.value("samples").toArray()) {
        const auto act=value.toObject(), handler=act.value("handler").toObject();
        lines<<stringValues(act.value("matchedBy").toArray()).join('/')+QStringLiteral(": ")+handler.value("status").toString();
        if (!handler.value("path").toString().isEmpty()) lines<<handler.value("path").toString();
        if (!handler.value("sha256").toString().isEmpty()) lines<<QStringLiteral("SHA-256: ")+handler.value("sha256").toString();
        if (!handler.value("storageHints").toArray().isEmpty())
            lines<<QStringLiteral("Literal storage hints: ")+QString::fromUtf8(QJsonDocument(handler.value("storageHints").toArray()).toJson(QJsonDocument::Compact));
    }
    if (actions.value("truncated").toBool()) lines<<QStringLiteral("More source registrations omitted from samples.");
    lines<<QStringLiteral("Target action registrations matching UID/AID: %1").arg(row.value("targetActions").toObject().value("count").toInt());
    const auto journal=row.value("questJournal").toObject();
    lines<<QStringLiteral("\nJournal evidence: %1 (association is not verified gameplay)").arg(journal.value("count").toInt());
    for (const auto value:journal.value("samples").toArray()) {
        const auto m=value.toObject();
        lines<<QStringLiteral("%1 / %2 · storage %3 · %4").arg(m.value("group").toString(),m.value("mission").toString()).arg(m.value("storageId").toInt()).arg(m.value("association").toString());
        for (const auto stage:m.value("states").toArray())
            lines<<stage.toObject().value("id").toString()+QStringLiteral(": ")+stage.toObject().value("description").toString();
    }
    if (journal.value("truncated").toBool()) lines<<QStringLiteral("More journal matches omitted from samples.");
    lines<<QStringLiteral("\nFull retained evidence: copy the JSON report. Never assign a source ID without review.");
    // Bound the visible text independently of the full report. Keep the
    // original evidence available via the JSON clipboard action.
    const auto detail=lines.join('\n');
    return detail.size()>65536 ? detail.left(65536)+QStringLiteral("\n[Display truncated; copy JSON for full evidence.]") : detail;
}
bool BbtkRegionScan::copyQuestPosition(const QString &id,bool destination) const
{
    const auto row=questRow(id);
    const auto p=row.value(destination?"candidatePosition":"sourcePosition").toArray();
    if (!questPosValid(p)) return false;
    return copyResult(QStringLiteral("%1,%2,%3").arg(p[0].toInt()).arg(p[1].toInt()).arg(p[2].toInt()).toUtf8());
}
bool BbtkRegionScan::acceptAssetPlan(const QJsonObject &obj)
{
    const auto ready=obj.value("readyToActivate");
    const auto mapping=obj.value("assetMapping").toArray();
    const int added=obj.value("newItems").toInt(-1);
    const int sprites=obj.value("newSprites").toInt(-1);
    const int reused=obj.value("reusedItems").toInt(-1);
    const auto payload=QJsonDocument::fromJson(m_package).object().value("payload").toObject();
    static const QRegularExpression hex(QStringLiteral("^[0-9a-f]{64}$"));
    if (obj.value("schema").toInt()!=1 || obj.value("phase").toString()!="read-only-asset-sync-plan"
        || !ready.isBool() || ready.toBool() || obj.value("packageSha256").toString()!=m_packageSha
        || obj.value("sourceMapName").toString()!=m_mapName || obj.value("targetMapName").toString()!=m_targetName
        || !obj.value("assetMapping").isArray() || mapping.size()!=payload.value("counts").toObject().value("distinctItems").toInt(-1)
        || added<0 || added>512 || sprites<0 || sprites>4096 || reused<0
        || qint64(added)+reused!=mapping.size() || !hex.match(obj.value("planSha256").toString()).hasMatch()
        || !obj.value("candidateHashes").isObject() || m_stdout.trimmed().size()>8*1024*1024)
        return false;
    const auto hashes=obj.value("candidateHashes").toObject();
    if (hashes.size()!=4) return false;
    for (const auto key:{"dat","spr","otb","xml"})
        if (!hex.match(hashes.value(key).toString()).hasMatch()) return false;
    QSet<int> sources,targets;
    int count=0;
    QStringList lines{QStringLiteral("Asset Sync Manager — plan for %1").arg(m_targetName),
        QStringLiteral("Existing items reused: %1").arg(reused),
        QStringLiteral("New items: %1 · New sprites: %2").arg(added).arg(sprites)};
    for (const auto value:mapping) {
        const auto row=value.toObject();
        const int sid=row.value("sourceServerId").toInt(-1), dst=row.value("targetServerId").toInt(-1);
        const int sc=row.value("sourceClientId").toInt(-1), dc=row.value("targetClientId").toInt(-1);
        const auto action=row.value("action").toString();
        if (sid<1 || sid>65535 || dst<1 || dst>65535 || sc<100 || sc>65535 || dc<100 || dc>65535
            || sources.contains(sid) || targets.contains(dst)
            || !hex.match(row.value("fingerprint").toString()).hasMatch()
            || (action!="REUSE_EXISTING" && action!="APPEND_STATIC_ITEM"))
            return false;
        sources.insert(sid); targets.insert(dst);
        if (action=="APPEND_STATIC_ITEM") ++count;
        if (lines.size()<19)
            lines<<QStringLiteral("SID %1 → %2 · CID %3 → %4 · %5").arg(sid).arg(dst).arg(sc).arg(dc).arg(action);
    }
    if (count!=added) return false;
    if (mapping.size()>16) lines<<QStringLiteral("Additional mappings in the full JSON report.");
    lines<<QStringLiteral("No map or catalogue written. New IDs require runtime/reserved-ID review.");
    m_assetPlan=obj;
    m_report=m_stdout;
    m_summary=lines.join('\n');
    m_status=added>0 ? QStringLiteral("Asset plan ready — explicit confirmation required for scratch output.")
        : QStringLiteral("All selected items already exist; no catalogue extension needed.");
    emit changed();
    return true;
}
bool BbtkRegionScan::acceptAssetStage(const QJsonObject &obj)
{
    const auto ready=obj.value("readyToActivate");
    const auto id=obj.value("transactionId").toString();
    static const QRegularExpression tx(QStringLiteral("^assets-[0-9a-f]{32}$"));
    static const QRegularExpression hex(QStringLiteral("^[0-9a-f]{64}$"));
    const auto path=QFileInfo(obj.value("directory").toString()).canonicalFilePath();
    const auto expected=QDir(m_assetScratch).filePath(id);
    if (obj.value("schema").toInt()!=1 || obj.value("phase").toString()!="disposable-asset-candidate"
        || !ready.isBool() || ready.toBool() || obj.value("plan").toObject()!=m_assetPlan
        || obj.value("candidateHashes").toObject()!=m_assetPlan.value("candidateHashes").toObject()
        || !tx.match(id).hasMatch() || path.isEmpty() || QDir::cleanPath(path)!=QDir::cleanPath(expected)
        || !hex.match(obj.value("manifestSha256").toString()).hasMatch()
        || obj.value("sourceRightsConfirmedByOperator").toBool()!=true)
        return false;
    // The Python writer independently reopens and checks every old/new
    // asset. The editor checks confined output paths and exact file hashes
    // before exposing the candidate profile, never loading it itself.
    const auto profilePath=QDir(path).filePath("candidate/profile.json");
    const auto backupPath=QDir(path).filePath("backup/profile.json");
    const QStringList roles{"dat","spr","otb","xml"};
    const QStringList names{"client.dat","client.spr","items.otb","items.xml"};
    const auto backupHashes=obj.value("backupHashes").toObject();
    const auto candidateHashes=obj.value("candidateHashes").toObject();
    const auto previous=m_assetPlan.value("targetProfile").toObject().value("files").toObject();
    for (const auto dir:{QStringLiteral("candidate"),QStringLiteral("backup")}) {
        const auto base=QDir(path).filePath(dir);
        if (QFileInfo(base).canonicalFilePath()!=base) return false;
        const auto config=QDir(base).filePath("profile.json");
        if (QFileInfo(config).canonicalFilePath()!=config) return false;
        QFile cf(config);
        if (!cf.open(QIODevice::ReadOnly) || cf.size()>65536) return false;
        const auto fields=QJsonDocument::fromJson(cf.readAll()).object();
        if (fields.value("format").toString()!="legacy-854-rgb16") return false;
        for (int i=0;i<roles.size();++i) {
            const auto role=roles[i];
            if (fields.value(role).toString()!=names[i]
                || backupHashes.value(role)!=previous.value(role).toObject().value("sha256")) return false;
            const auto file=QDir(base).filePath(names[i]);
            if (QFileInfo(file).canonicalFilePath()!=file) return false;
            QFile f(file);
            if (!f.open(QIODevice::ReadOnly)) return false;
            QCryptographicHash hash(QCryptographicHash::Sha256);
            if (!hash.addData(&f)) return false;
            const auto wanted=(dir=="backup" ? backupHashes : candidateHashes).value(role).toString();
            if (QString::fromLatin1(hash.result().toHex())!=wanted) return false;
        }
    }
    m_candidateProfile=profilePath;
    m_report=m_stdout;
    m_summary=QStringLiteral("Disposable catalogue candidate created:\n%1\nBackup: %2\n"
        "New items: %3 · New sprites: %4\nNo map changed. Use this candidate profile only for another disposable preview.")
        .arg(profilePath).arg(backupPath).arg(m_assetPlan.value("newItems").toInt()).arg(m_assetPlan.value("newSprites").toInt());
    m_status=QStringLiteral("Candidate verified — NOT activated.");
    emit changed();
    return true;
}
namespace {
bool hexDigest(const QString &text)
{
    static const QRegularExpression pattern(QStringLiteral("^[0-9a-f]{64}$"));
    return pattern.match(text).hasMatch();
}
bool safeRelative(const QString &path)
{
    if (path.isEmpty() || path.contains('\\') || path.contains(':') || QDir::isAbsolutePath(path)) return false;
    for (const auto &part:path.split('/'))
        if (part.isEmpty() || part=="." || part=="..") return false;
    return true;
}
bool verifyFiles(const QString &base,const QJsonObject &manifest,const QString &mapName)
{
    if (QFileInfo(base).canonicalFilePath()!=base || manifest.isEmpty() || !manifest.contains(mapName)) return false;
    for (auto it=manifest.constBegin();it!=manifest.constEnd();++it) {
        if (!safeRelative(it.key()) || !hexDigest(it.value().toString())) return false;
        const auto path=QDir(base).filePath(it.key());
        if (QFileInfo(path).canonicalFilePath()!=path) return false;
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) return false;
        QCryptographicHash hash(QCryptographicHash::Sha256);
        if (!hash.addData(&f) || QString::fromLatin1(hash.result().toHex())!=it.value().toString()) return false;
    }
    return true;
}
bool sameDiskReceipt(const QString &path,QJsonObject receipt)
{
    if (QFileInfo(path).canonicalFilePath()!=path) return false;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || f.size()>16*1024*1024) return false;
    receipt.remove("directory");
    QJsonParseError error;
    const auto doc=QJsonDocument::fromJson(f.readAll(),&error);
    return error.error==QJsonParseError::NoError && doc.isObject() && doc.object()==receipt;
}
bool expectedBackup(const QJsonObject &target,const QJsonObject &files,const QString &mapName)
{
    const auto map=target.value("map").toObject();
    if (map.value("name").toString()!=mapName || !hexDigest(map.value("sha256").toString())
        || files.value(mapName)!=map.value("sha256")) return false;
    QStringList expected,actual;
    const auto sidecars=target.value("sidecars").toObject();
    for (auto it=sidecars.constBegin();it!=sidecars.constEnd();++it) {
        const auto row=it.value().toObject();
        if (!hexDigest(row.value("sha256").toString())) return false;
        expected<<row.value("name").toString()+":"+row.value("sha256").toString();
    }
    for (auto it=files.constBegin();it!=files.constEnd();++it)
        if (it.key()!=mapName) actual<<QFileInfo(it.key()).fileName()+":"+it.value().toString();
    expected.sort(); actual.sort();
    return expected==actual;
}
}
bool BbtkRegionScan::acceptZoneStage(const QJsonObject &obj)
{
    static const QRegularExpression idPattern(QStringLiteral("^region-[0-9a-f]{32}$"));
    const auto ready=obj.value("readyToActivate");
    const auto id=obj.value("transactionId").toString(),name=obj.value("mapName").toString();
    const auto root=QFileInfo(obj.value("directory").toString()).canonicalFilePath();
    const auto backup=obj.value("backupFiles").toObject(),candidate=obj.value("candidateFiles").toObject();
    const auto counts=m_zoneReport.value("counts").toObject(),decisions=counts.value("decisions").toObject();
    const int changedTiles=decisions.value(m_zoneOperation=="add"?"SET_PZ_BIT":"CLEAR_PZ_BIT").toInt();
    if(m_zoneInputs.size()!=4||m_zoneReport.isEmpty()||m_zoneKind!="protection"
       ||obj.value("schema").toString()!="bbtk-disposable-geometry-v1"
       ||obj.value("transactionKind").toString()!="PROTECTION_ZONE"
       ||obj.value("status").toString()!="DISPOSABLE_CANDIDATE"||!ready.isBool()||ready.toBool()
       ||!idPattern.match(id).hasMatch()||root.isEmpty()||root!=QDir(m_zoneScratch).filePath(id)
       ||!safeRelative(name)||name.contains('/')||name!=m_targetName
       ||obj.value("zoneReviewSha256")!=m_zoneReport.value("reviewSha256")
       ||!hexDigest(obj.value("candidateReviewSha256").toString())
       ||obj.value("selection")!=m_zoneReport.value("selection")||obj.value("zoneDraft")!=m_zoneReport.value("draft")
       ||obj.value("target")!=m_zoneReport.value("map")||changedTiles<=0
       ||obj.value("changedTiles")!=QJsonValue(changedTiles)
       ||obj.value("unchangedTiles")!=QJsonValue(counts.value("cells").toInt()-changedTiles)
       ||!hexDigest(obj.value("manifestSha256").toString())
       ||!expectedBackup(obj.value("target").toObject(),backup,name)
       ||backup.keys()!=candidate.keys()||backup.value(name)==candidate.value(name))return false;
    for(auto it=backup.constBegin();it!=backup.constEnd();++it)
        if(it.key()!=name&&candidate.value(it.key())!=it.value())return false;
    if(!sameDiskReceipt(QDir(root).filePath("transaction.json"),obj)
       ||!verifyFiles(QDir(root).filePath("backup"),backup,name)
       ||!verifyFiles(QDir(root).filePath("candidate"),candidate,name)
       ||!verifyFiles(QFileInfo(m_zoneInputs[3]).absolutePath(),backup,name))return false;
    m_zoneReceipt=obj;m_zoneDirectory=root;m_zoneCandidateMap=QDir(root).filePath("candidate/"+name);
    m_report=m_stdout;
    m_summary=QStringLiteral("Verified disposable PZ candidate:\n%1\nBackup: %2\nChanged tiles: %3 · unchanged: %4\nNot activated. Native map/export/runtime QA required.")
        .arg(m_zoneCandidateMap,QDir(root).filePath("backup/"+name)).arg(changedTiles).arg(obj.value("unchangedTiles").toInt());
    m_status=QStringLiteral("PZ candidate verified — NOT activated.");
    emit changed();return true;
}
bool BbtkRegionScan::acceptZoneRestore(const QJsonObject &obj)
{
    static const QRegularExpression idPattern(QStringLiteral("^restored-[0-9a-f]{32}$"));
    const auto root=QFileInfo(obj.value("directory").toString()).canonicalFilePath();
    const auto id=QFileInfo(root).fileName(),name=m_zoneReceipt.value("mapName").toString();
    const auto backup=m_zoneReceipt.value("backupFiles").toObject(),candidate=m_zoneReceipt.value("candidateFiles").toObject();
    const auto ready=obj.value("readyToActivate");
    if(m_zoneReceipt.value("transactionKind").toString()!="PROTECTION_ZONE"
       ||obj.value("schema").toString()!="bbtk-disposable-geometry-v1"||obj.value("status").toString()!="RESTORED_COPY"
       ||!ready.isBool()||ready.toBool()||root.isEmpty()||!idPattern.match(id).hasMatch()||root!=QDir(m_zoneScratch).filePath(id)
       ||obj.value("transactionId")!=m_zoneReceipt.value("transactionId")
       ||obj.value("sourceManifestSha256")!=m_zoneReceipt.value("manifestSha256")
       ||obj.value("restoredFiles").toObject()!=backup||!hexDigest(obj.value("sha256").toString())
       ||!sameDiskReceipt(QDir(root).filePath("rollback.json"),obj)
       ||!sameDiskReceipt(QDir(m_zoneDirectory).filePath("transaction.json"),m_zoneReceipt)
       ||!verifyFiles(QDir(m_zoneDirectory).filePath("backup"),backup,name)
       ||!verifyFiles(QDir(m_zoneDirectory).filePath("candidate"),candidate,name)
       ||!verifyFiles(QDir(root).filePath("restored"),backup,name))return false;
    m_zoneRestoredMap=QDir(root).filePath("restored/"+name);
    m_report=m_stdout;
    m_summary=QStringLiteral("Verified restored PZ backup:\n%1\nCandidate retained:\n%2\nNeither map is activated.").arg(m_zoneRestoredMap,m_zoneCandidateMap);
    m_status=QStringLiteral("PZ backup restored to a new copy — NOT activated.");
    emit changed();return true;
}
bool BbtkRegionScan::acceptGeometryStage(const QJsonObject &obj)
{
    static const QRegularExpression idPattern(QStringLiteral("^region-[0-9a-f]{32}$"));
    const auto ready=obj.value("readyToActivate");
    const auto id=obj.value("transactionId").toString();
    const auto name=obj.value("mapName").toString();
    const auto root=QFileInfo(obj.value("directory").toString()).canonicalFilePath();
    const auto backup=obj.value("backupFiles").toObject();
    const auto candidate=obj.value("candidateFiles").toObject();
    const auto policy=obj.value("assetPolicy").toString();
    if (obj.value("schema").toString()!="bbtk-disposable-geometry-v1"
        || obj.value("status").toString()!="DISPOSABLE_CANDIDATE" || !ready.isBool() || ready.toBool()
        || !idPattern.match(id).hasMatch() || root.isEmpty() || root!=QDir(m_geometryScratch).filePath(id)
        || !safeRelative(name) || name.contains('/') || name!=m_targetName
        || obj.value("packageSha256").toString()!=m_packageSha
        || obj.value("planSha256")!=m_geometryPlan.value("planSha256")
        || obj.value("anchor").toArray()!=m_planAnchor
        || obj.value("source")!=m_geometryPlan.value("source") || obj.value("target")!=m_geometryPlan.value("target")
        || obj.value("addedTiles").toInt(-1)!=m_geometryPlan.value("placement").toObject().value("selectedTiles").toInt()
        || !obj.value("sourceRightsConfirmedByOperator").toBool()
        || !hexDigest(obj.value("manifestSha256").toString())
        || !hexDigest(obj.value("assetMappingSha256").toString()) || !obj.value("assetMapping").isArray()
        || (policy!="IDENTICAL_PROFILE" && (policy!="REUSE_EXISTING_STATIC" || !m_geometryAllowRemap))
        || !expectedBackup(obj.value("target").toObject(),backup,name)
        || backup.keys()!=candidate.keys() || backup.value(name)==candidate.value(name))
        return false;
    for (auto it=backup.constBegin();it!=backup.constEnd();++it)
        if (it.key()!=name && candidate.value(it.key())!=it.value()) return false;
    if (!sameDiskReceipt(QDir(root).filePath("transaction.json"),obj)
        || !verifyFiles(QDir(root).filePath("backup"),backup,name)
        || !verifyFiles(QDir(root).filePath("candidate"),candidate,name))
        return false;
    m_geometryReceipt=obj;
    m_geometryDirectory=root;
    m_candidateMap=QDir(root).filePath("candidate/"+name);
    m_report=m_stdout;
    m_summary=QStringLiteral("Disposable map candidate:\n%1\nBackup: %2\nAdded tiles: %3 · %4\n"
        "Do not load into the active document or publish. Native/runtime QA required.")
        .arg(m_candidateMap).arg(QDir(root).filePath("backup/"+name))
        .arg(obj.value("addedTiles").toInt()).arg(policy);
    m_status=QStringLiteral("Map candidate verified — NOT activated.");
    emit changed();
    return true;
}
bool BbtkRegionScan::acceptGeometryRestore(const QJsonObject &obj)
{
    const auto root=QFileInfo(obj.value("directory").toString()).canonicalFilePath();
    static const QRegularExpression idPattern(QStringLiteral("^restored-[0-9a-f]{32}$"));
    const auto id=QFileInfo(root).fileName();
    const auto name=m_geometryReceipt.value("mapName").toString();
    const auto backup=m_geometryReceipt.value("backupFiles").toObject();
    const auto ready=obj.value("readyToActivate");
    if (obj.value("schema").toString()!="bbtk-disposable-geometry-v1" || obj.value("status").toString()!="RESTORED_COPY"
        || !ready.isBool() || ready.toBool() || root.isEmpty() || !idPattern.match(id).hasMatch()
        || root!=QDir(m_geometryScratch).filePath(id)
        || obj.value("transactionId")!=m_geometryReceipt.value("transactionId")
        || obj.value("sourceManifestSha256")!=m_geometryReceipt.value("manifestSha256")
        || obj.value("restoredFiles").toObject()!=backup
        || !hexDigest(obj.value("sha256").toString())
        || !sameDiskReceipt(QDir(root).filePath("rollback.json"),obj)
        || !sameDiskReceipt(QDir(m_geometryDirectory).filePath("transaction.json"),m_geometryReceipt)
        || !verifyFiles(QDir(m_geometryDirectory).filePath("backup"),backup,name)
        || !verifyFiles(QDir(m_geometryDirectory).filePath("candidate"),m_geometryReceipt.value("candidateFiles").toObject(),name)
        || !verifyFiles(QDir(root).filePath("restored"),backup,name))
        return false;
    m_restoredMap=QDir(root).filePath("restored/"+name);
    m_report=m_stdout;
    m_summary=QStringLiteral("Verified restored copy:\n%1\nCandidate retained:\n%2\nNeither map is activated.").arg(m_restoredMap).arg(m_candidateMap);
    m_status=QStringLiteral("Backup restored to a new copy — NOT activated.");
    emit changed();
    return true;
}
bool BbtkRegionScan::acceptPreview(const QJsonObject &obj)
{
    const auto ready = obj.value("readyToImport");
    const int width = (m_rect[2].toInt()-m_rect[0].toInt()+1)*16;
    const int height = (m_rect[3].toInt()-m_rect[1].toInt()+1)*16;
    if (obj.value("schema").toInt() != 1 || obj.value("phase").toString() != "read-only-preview"
        || !ready.isBool() || ready.toBool() || obj.value("rect").toArray() != m_rect
        || obj.value("floor").toInt(-1) != m_floors[0].toInt()
        || obj.value("map").toObject().value("name").toString() != m_mapName
        || obj.value("tilePixels").toInt() != 16 || obj.value("width").toInt() != width
        || obj.value("height").toInt() != height || !obj.value("towns").isArray()
        || !obj.value("missingServerIds").isArray())
        return false;
    const auto encoded = obj.value("pngBase64").toString().toLatin1();
    const auto decoded = QByteArray::fromBase64(encoded);
    if (decoded.isEmpty() || decoded.toBase64() != encoded || decoded.size()>8*1024*1024)
        return false;
    QBuffer buffer;
    buffer.setData(decoded);
    if (!buffer.open(QIODevice::ReadOnly)) return false;
    QImageReader reader(&buffer, "png");
    if (reader.size() != QSize(width,height)) return false;
    const QImage image = reader.read();
    if (image.isNull() || image.size() != QSize(width,height)) return false;

    if (!m_previewDir) m_previewDir = std::make_unique<QTemporaryDir>();
    if (!m_previewDir->isValid()) return false;
    const auto path = m_previewDir->filePath(QStringLiteral("preview-%1.png").arg(++m_previewGeneration));
    if (!image.save(path,"PNG")) return false;
    m_previewUrl = QUrl::fromLocalFile(path);
    m_previewRect = m_rect.toVariantList();
    m_previewFloor = m_floors[0].toInt();
    m_previewTowns = obj.value("towns").toArray().toVariantList();
    m_previewBounds = obj.value("floorBounds").toArray().toVariantList();
    m_previewInfo = QStringLiteral("%1 · Z %2 · %3 visible tiles · %4 unresolved item IDs · %5 marked tiles")
        .arg(m_mapName).arg(m_previewFloor).arg(obj.value("visibleTiles").toInt())
        .arg(obj.value("missingServerIds").toArray().size()).arg(obj.value("warningTiles").toInt());
    m_status = QStringLiteral("Source preview ready — drag to select; scan before importing.");
    emit changed();
    return true;
}
void BbtkRegionScan::cancel()
{
    if (!busy()) return;
    m_stopReason = QStringLiteral("Scan cancelled. No report accepted.");
    m_process.kill();
}
bool BbtkRegionScan::copyReport() const
{
    return hasReport() && copyResult(m_report);
}
bool BbtkRegionScan::copyPackage() const
{
    return hasPackage() && copyResult(m_package);
}
bool BbtkRegionScan::copyResult(const QByteArray &bytes) const
{
    if (busy() || bytes.isEmpty() || !qobject_cast<QGuiApplication *>(QCoreApplication::instance())) return false;
    auto *clipboard = QGuiApplication::clipboard();
    if (!clipboard) return false;
    clipboard->setText(QString::fromUtf8(bytes));
    return true;
}
