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
    if (m_mode != Mode::Plan) {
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
void BbtkRegionScan::clearReport()
{
    if (busy()) return;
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
    if (busy() || m_mode != Mode::Plan) return;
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
bool BbtkRegionScan::startJob(const QVariantMap &c, Mode mode)
{
    if (busy()) return false;
    m_mode = mode;
    m_planInput.reset();
    m_report.clear();
    if (mode != Mode::Plan) {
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
    const QString script = inputFile(QDir(repo).filePath("tools/smart-region-scan.py"), "py");
    // Do not permit a repository symlink to redirect execution elsewhere.
    if (script.isEmpty() || !QDir(repo).relativeFilePath(script).startsWith(QStringLiteral("tools/")))
        return reject(QStringLiteral("Scanner is missing from this BBTK checkout (Phase 1A required)."));
    const QString map = inputFile(c.value("map"), "otbm");
    const QString source = inputFile(c.value("sourceProfile"), "json");
    const QString target = inputFile(c.value("targetProfile"), "json");
    if (map.isEmpty() || source.isEmpty() || ((mode == Mode::Scan || mode == Mode::Plan) && target.isEmpty()))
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
    if (mode == Mode::Plan) {
        const auto payload = QJsonDocument::fromJson(m_package).object().value("payload").toObject();
        const auto selection = payload.value("selection").toObject();
        const auto origin = payload.value("provenance").toObject().value("map").toObject();
        if (selection.value("rect").toArray() != m_rect || selection.value("floors").toArray() != m_floors
            || origin.value("name").toString() != QFileInfo(map).fileName())
            return reject(QStringLiteral("Source selection changed. Prepare a new Smart Copy package."));
        const QString targetMap = inputFile(c.value("targetMap"), "otbm");
        const auto anchor = c.value("anchor").toList();
        int x,y,z;
        if (targetMap.isEmpty() || targetMap == map || anchor.size()!=3
            || !number(anchor[0],65535,x) || !number(anchor[1],65535,y) || !number(anchor[2],15,z))
            return reject(QStringLiteral("Choose a separate saved destination OTBM and a valid X/Y/Z anchor."));
        if (x+r[2]-r[0]>65535 || y+r[3]-r[1]>65535 || z+bottom-top>15)
            return reject(QStringLiteral("Destination footprint extends beyond X/Y/Z bounds."));
        m_targetName=QFileInfo(targetMap).fileName();
        m_planAnchor=QJsonArray{x,y,z};
        m_planRect=QJsonArray{x,y,x+r[2]-r[0],y+r[3]-r[1]};
        m_planFloors=QJsonArray{};
        for (int f=z;f<=z+bottom-top;++f) m_planFloors.append(f);
        // The package stays in memory. Only a private, auto-removed temporary
        // file is handed to the read-only Python planner; no clipboard read.
        m_planInput=std::make_unique<QTemporaryFile>(QDir::temp().filePath("bbtk-region-XXXXXX.json"));
        if (!m_planInput->open() || m_planInput->write(m_package)!=m_package.size() || !m_planInput->flush())
            return reject(QStringLiteral("Cannot stage temporary Smart Copy input."));
        m_planInput->close();
        args << "--plan-paste" << m_planInput->fileName()
             << "--target-map" << targetMap << "--target-profile" << target
             << "--anchor" << QString::number(x) << QString::number(y) << QString::number(z);
    } else {
        if (preview) args << "--preview";
        else if (mode == Mode::Package) args << "--package";
        else args << "--target-profile" << target;
        args << "--rect";
        for (const int n : r) args << QString::number(n);
        args << "--floors";
        for (int z = top; z <= bottom; ++z) args << QString::number(z);
    }
    QString python = localPath(c.value("python"));
    if (python.isEmpty()) python = QStringLiteral("python");
    auto env = QProcessEnvironment::systemEnvironment();
    env.remove(QStringLiteral("PYTHONPATH"));
    env.remove(QStringLiteral("PYTHONHOME"));
    env.insert(QStringLiteral("PYTHONUTF8"), QStringLiteral("1"));
    env.insert(QStringLiteral("PYTHONDONTWRITEBYTECODE"), QStringLiteral("1"));
    m_process.setProcessEnvironment(env);
    m_process.setWorkingDirectory(repo);
    m_stdout.clear(); m_stderr.clear(); m_report.clear(); m_summary.clear(); m_stopReason.clear();
    m_mapName = QFileInfo(map).fileName();
    m_busy = true;
    m_status = preview ? QStringLiteral("Rendering isolated source preview…")
        : mode == Mode::Package ? QStringLiteral("Creating inert Smart Copy package…")
        : mode == Mode::Plan ? QStringLiteral("Checking saved destination and source package…")
        : QStringLiteral("Scanning source in a separate read-only process…");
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
    m_status=QStringLiteral("Destination plan complete — BLOCKED, no map written.");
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
