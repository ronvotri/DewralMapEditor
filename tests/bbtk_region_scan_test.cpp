#include "bbtkregionscan.h"
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QThread>
#include <QUrl>
#include <cstdio>

static bool check(bool ok, const char *message)
{
    if (!ok) std::fprintf(stderr,"%s\n",message);
    return ok;
}
static bool write(const QString &path,const QByteArray &bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size();
}
static QByteArray read(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray{};
}
static bool waitForJob(BbtkRegionScan &service)
{
    QElapsedTimer timer; timer.start();
    while (service.busy() && timer.elapsed() < 8000) {
        QCoreApplication::processEvents();
        QThread::msleep(10);
    }
    return !service.busy();
}
int main(int argc,char **argv)
{
    QCoreApplication app(argc,argv);
    QTemporaryDir temp;
    if (!temp.isValid()) return 1;
    const auto repo=temp.filePath("repo & space");
    const auto script=QDir(repo).filePath("tools/smart-region-scan.py");
    const auto map=temp.filePath("source & map.otbm");
    const auto source=temp.filePath("source profile.json");
    const auto target=temp.filePath("target profile.json");
    const QByteArray marker("read-only marker");
    if (!write(map,marker) || !write(source,"{}") || !write(target,"{}")) return 1;
    // Real QProcess boundary, deterministic scanner contract fixture. The
    // independent Python implementation has its own synthetic catalogue tests.
    const QByteArray fixture =
        "import sys,json,pathlib\n"
        "a=sys.argv[1:]\n"
        "assert a[0]=='--map' and pathlib.Path(a[1]).name=='source & map.otbm'\n"
        "assert a[2]=='--source-profile' and pathlib.Path(a[3]).name=='source profile.json'\n"
        "assert a[4]=='--target-profile' and pathlib.Path(a[5]).name=='target profile.json'\n"
        "assert a[6:]==['--rect','100','200','101','201','--floors','5','6','7']\n"
        "print(json.dumps(dict(schema=1,phase='read-only-scan',readyToImport=False,assets=[],summary={'EXACT_MATCH':2},region=dict(map={'name':pathlib.Path(a[1]).name},selection=dict(rect=[100,200,101,201],floors=[5,6,7]),counts=dict(tiles=4,items=8,npc=1,monster=0)))))\n";
    if (!write(script,fixture)) return 1;
    BbtkRegionScan service;
    QVariantMap c{{"repository",QUrl::fromLocalFile(repo).toString()},
        {"map",QUrl::fromLocalFile(map).toString()},{"sourceProfile",source},{"targetProfile",target},
        {"python","python"},{"rect",QVariantList{100,200,101,201}},{"top",5},{"bottom",7}};
    if (!check(!service.start({}) && !service.hasReport() && !service.busy(),"Unsafe empty request accepted")) return 1;
    auto bad=c; bad["bottom"]=4;
    if (!check(!service.start(bad),"Reversed floor range accepted")) return 1;
    bad=c; bad["rect"]=QVariantList{0,0,65535,65535};
    if (!check(!service.start(bad),"Oversized rectangle accepted")) return 1;
    if (!check(service.start(c) && !service.start(c) && waitForJob(service) && service.hasReport()
               && service.status().startsWith("Analysis complete") && service.summary().contains("EXACT_MATCH: 2")
               && service.summary().contains("Tiles: 4"),qPrintable(service.status()))) return 1;
    if (!check(read(map)==marker && read(source)=="{}" && read(target)=="{}","Source fixture was changed")) return 1;
    if (!write(script,"print('not json')\n") || !check(service.start(c) && waitForJob(service) && !service.hasReport(),"Malformed report accepted")) return 1;
    QByteArray stale=fixture; stale.replace("floors=[5,6,7]","floors=[6,7,8]");
    if (!write(script,stale) || !check(service.start(c) && waitForJob(service) && !service.hasReport(),"Mismatched selection accepted")) return 1;
    QByteArray unsafe=fixture; unsafe.replace("readyToImport=False","readyToImport=True");
    if (!write(script,unsafe) || !check(service.start(c) && waitForJob(service) && !service.hasReport(),"Import-ready response accepted")) return 1;
    if (!write(script,"import sys\nprint('missing sprite',file=sys.stderr)\nsys.exit(2)\n")
        || !check(service.start(c) && waitForJob(service) && !service.hasReport() && service.status().contains("missing sprite"),"Process error lost")) return 1;
    if (!write(script,"import time\ntime.sleep(20)\n") || !check(service.start(c),"Could not start cancel fixture")) return 1;
    QElapsedTimer elapsed; elapsed.start();
    while (elapsed.elapsed()<200) { QCoreApplication::processEvents(); QThread::msleep(10); }
    service.cancel();
    if (!check(waitForJob(service) && !service.hasReport() && service.status().contains("cancelled"),"Cancellation did not discard report")) return 1;
    if (!write(script,fixture)) return 1;
    bad=c; bad["python"]=temp.filePath("missing-python.exe");
    if (!check(service.start(bad) && waitForJob(service) && !service.hasReport(),"Failed launch retained report")) return 1;
    if (!check(service.start(c) && waitForJob(service) && service.hasReport(),"Service did not recover after failure")) return 1;
    const QByteArray previewFixture =
        "import sys,json,pathlib,base64,struct,zlib\n"
        "a=sys.argv[1:]; assert a[4:]==['--preview','--rect','100','200','101','201','--floors','5']\n"
        "def chunk(k,v): return struct.pack('>I',len(v))+k+v+struct.pack('>I',zlib.crc32(k+v))\n"
        "png=b'\\x89PNG\\r\\n\\x1a\\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',32,32,8,2,0,0,0))+chunk(b'IDAT',zlib.compress((b'\\0'+b'\\x00\\x64\\x00'*32)*32))+chunk(b'IEND',b'')\n"
        "print(json.dumps(dict(schema=1,phase='read-only-preview',readyToImport=False,map=dict(name=pathlib.Path(a[1]).name),rect=[100,200,101,201],floor=5,tilePixels=16,width=32,height=32,visibleTiles=2,floorBounds=[100,200,101,200],towns=[dict(name='Town',x=100,y=200,z=5)],missingServerIds=[],warningTiles=0,pngBase64=base64.b64encode(png).decode())))\n";
    auto p=c; p["bottom"]=5; p.remove("targetProfile");
    if (!write(script,previewFixture)
        || !check(service.startPreview(p) && waitForJob(service) && service.previewUrl().isLocalFile()
                  && QFileInfo(service.previewUrl().toLocalFile()).isFile()
                  && service.previewFloor()==5 && service.previewRect()==QVariantList{100,200,101,201}
                  && service.previewTowns().size()==1 && !service.hasReport(),
                  qPrintable(service.status()))) return 1;
    const auto previewPath=service.previewUrl().toLocalFile();
    auto wrong=previewFixture; wrong.replace("floor=5,tilePixels","floor=6,tilePixels");
    if (!write(script,wrong)
        || !check(service.startPreview(p) && waitForJob(service) && service.previewUrl().isEmpty()
                  && !QFileInfo(previewPath).exists(),"Stale preview accepted or retained")) return 1;
    auto invalid=previewFixture; invalid.replace("width=32,height=32","width=16,height=32");
    if (!write(script,invalid)
        || !check(service.startPreview(p) && waitForJob(service) && service.previewUrl().isEmpty(),"Mismatched PNG dimensions accepted")) return 1;
    if (!write(script,previewFixture)
        || !check(service.startPreview(p) && waitForJob(service) && service.previewUrl().isLocalFile(),"Preview recovery failed")) return 1;
    const auto lastPath=service.previewUrl().toLocalFile();
    service.clearPreview();
    if (!check(service.previewUrl().isEmpty() && !QFileInfo(lastPath).exists() && read(map)==marker
                 && read(source)=="{}" && read(target)=="{}","Preview cleanup or read-only guarantee failed")) return 1;
    // Isolated native process test: this fixture tests envelope and argv only.
    // The real Python builder's separate tests check the checksum and tile tree.
    const QByteArray packageFixture =
        "import sys,json,pathlib\n"
        "a=sys.argv[1:]; assert a[4:]==['--package','--rect','100','200','101','201','--floors','5','6','7']\n"
        "p=dict(schema='bbtk-smart-region-package-v1',readyToImport=False,policy=dict(activation='NONE',assetMode='REFERENCES_ONLY',sourceRights='REVIEW_REQUIRED'),provenance=dict(map=dict(name=pathlib.Path(a[1]).name)),selection=dict(rect=[100,200,101,201],floors=[5,6,7],anchor=[100,200,5]),counts=dict(tiles=1,items=1,distinctItems=1),sourceTiles=[{}],assets=[dict(status='MISSING_DEPENDENCY')],pendingMetadata={})\n"
        "print(json.dumps(dict(phase='smart-copy-package',payload=p,sha256='a'*64)))\n";
    auto pc=c; pc.remove("targetProfile");
    if (!write(script,packageFixture) || !check(service.startPackage(pc) && waitForJob(service)
        && service.hasPackage() && !service.hasReport() && service.summary().contains("Unresolved assets: 1"),
        qPrintable(service.status()))) return 1;
    auto stalePackage=packageFixture; stalePackage.replace("anchor=[100,200,5]","anchor=[100,200,6]");
    if (!write(script,stalePackage) || !check(service.startPackage(pc) && waitForJob(service)
        && !service.hasPackage(),"Mismatched package anchor accepted")) return 1;
    auto activePackage=packageFixture; activePackage.replace("readyToImport=False","readyToImport=True");
    if (!write(script,activePackage) || !check(service.startPackage(pc) && waitForJob(service)
        && !service.hasPackage(),"Import-ready package accepted")) return 1;
    if (!write(script,packageFixture) || !check(service.startPackage(pc) && waitForJob(service)
        && service.hasPackage(),"Package recovery failed")) return 1;
    // Planner accepts only a saved target plus the current inert package.
    const auto dest=temp.filePath("destination & map.otbm");
    if (!write(dest,"target marker")) return 1;
    const QByteArray planFixture =
        "import sys,json,pathlib\n"
        "a=sys.argv[1:]; assert a[4]=='--plan-paste' and a[6]=='--target-map' and pathlib.Path(a[7]).name=='destination & map.otbm'\n"
        "assert a[8]=='--target-profile' and a[10:]==['--anchor','300','400','3']\n"
        "p=json.loads(pathlib.Path(a[5]).read_text()); assert p['sha256']=='a'*64\n"
        "audit=dict(occupiedTiles=1,tileOverlaps=dict(samples=[dict(position=[300,400,3])]))\n"
        "audit.update({k:dict(count=0) for k in ['actorOverlaps','spawnEnvelopeWarnings','townWaypointOverlaps','globalIdCollisionEvidence','opaqueTargetObjects']})\n"
        "print(json.dumps(dict(schema=1,phase='read-only-paste-plan',status='BLOCKED',readyToImport=False,packageSha256=p['sha256'],source=p['payload']['provenance'],target=dict(map=dict(name=pathlib.Path(a[7]).name)),placement=dict(anchor=[300,400,3],rect=[300,400,301,401],floors=[3,4,5],overlapPolicy='EMPTY_ONLY',selectedTiles=1,occupiedTiles=1,unoccupiedTilePositions=0),destinationAudit=audit,assetSummary={'MISSING_DEPENDENCY':1},unresolvedAssets=1,pendingMetadataCounts={},blockers=['PASTE_TRANSACTION_NOT_IMPLEMENTED'],planSha256='b'*64)))\n";
    auto dc=c; dc["targetMap"]=dest; dc["anchor"]=QVariantList{300,400,3};
    if (!write(script,planFixture) || !check(service.startPlan(dc) && waitForJob(service)
        && service.hasPackage() && service.hasPlan() && service.hasReport()
        && service.summary().contains("occupied: 1"),qPrintable(service.status()))) return 1;
    service.clearPlan();
    if (!check(service.hasPackage() && !service.hasReport() && !service.hasPlan(),"Changing destination discarded package or retained stale plan")) return 1;
    auto stalePlan=planFixture; stalePlan.replace("anchor=[300,400,3]","anchor=[301,400,3]");
    if (!write(script,stalePlan) || !check(service.startPlan(dc) && waitForJob(service)
        && service.hasPackage() && !service.hasPlan(),"Stale destination accepted")) return 1;
    auto activePlan=planFixture; activePlan.replace("readyToImport=False","readyToImport=True");
    if (!write(script,activePlan) || !check(service.startPlan(dc) && waitForJob(service)
        && !service.hasPlan() && service.hasPackage(),"Import-ready plan accepted")) return 1;
    auto invalidDest=dc; invalidDest["anchor"]=QVariantList{300,400,15};
    if (!check(!service.startPlan(invalidDest) && service.hasPackage(),"Out-of-bounds destination accepted")) return 1;
    invalidDest=dc; invalidDest["targetMap"]=map;
    if (!check(!service.startPlan(invalidDest) && service.hasPackage(),"Original source selected as target")) return 1;
    if (!write(script,planFixture) || !check(service.startPlan(dc) && waitForJob(service) && service.hasPlan(),"Plan recovery failed")) return 1;
    // Quest viewer consumes only a package-matched, inert report. Real
    // source XML/Lua hashing and global-ID scans are tested in BBTK CI.
    auto questPackage=packageFixture;
    questPackage.replace("pendingMetadata={}","pendingMetadata=dict(quests=[dict(position=[100,200,5],slot=[1],serverId=100,aid=20,uid=55000)])");
    if (!write(script,questPackage) || !check(service.startPackage(pc) && waitForJob(service) && service.hasPackage(),"Quest package fixture failed")) return 1;
    const auto sourceRoot=temp.filePath("OT source & root");
    const auto targetRoot=temp.filePath("OT target & root");
    QDir().mkpath(sourceRoot); QDir().mkpath(targetRoot);
    const QByteArray questFixture=
        "import sys,json,pathlib\n"
        "a=sys.argv[1:]; assert a[4]=='--quest-reference' and a[6]=='--target-map' and a[8]=='--target-profile'\n"
        "assert a[10:14]==['--anchor','300','400','3'] and a[14]=='--source-root' and pathlib.Path(a[15]).name=='OT source & root' and a[16]=='--target-root' and pathlib.Path(a[17]).name=='OT target & root'\n"
        "p=json.loads(pathlib.Path(a[5]).read_text()); assert p['sha256']=='a'*64\n"
        "empty=dict(count=0,samples=[],truncated=False); hit=dict(count=1,samples=[dict(position=[900,900,7],slot=[1],serverId=100)],truncated=False)\n"
        "actions=dict(count=1,samples=[dict(matchedBy=['UID'],handler=dict(status='SCRIPT_HASHED_REFERENCE_ONLY',path='data/actions/scripts/quest/demo.lua',sha256='c'*64,storageHints=[50005]))],truncated=False)\n"
        "journal=dict(count=1,samples=[dict(group='Danger Room',mission='Trial',storageId=50005,association='LEXICAL_SCRIPT_HINT',states=[dict(id='1',description='<b>Inert text</b>')])],truncated=False)\n"
        "r=dict(referenceId='qref-'+'1'*24,sourcePosition=[100,200,5],candidatePosition=[300,400,3],slot=[1],sourceServerId=100,sourceAid=20,sourceUid=55000,sourceOccurrences=dict(UID=hit,AID=hit),targetCollisions=dict(UID=hit,AID=empty),sourceActions=actions,targetActions=empty,questJournal=journal,conditions=None,rewards=None,activation='NONE',status='REFERENCE_ONLY',blockers=['MANUAL_GAMEPLAY_REVIEW_REQUIRED','TARGET_UID_OCCUPIED'])\n"
        "print(json.dumps(dict(schema=1,phase='quest-reference-library',readyToImport=False,packageSha256=p['sha256'],pastePlanSha256='b'*64,source=p['payload']['provenance'],target=dict(map=dict(name=pathlib.Path(a[7]).name)),anchor=[300,400,3],sourceRegistry=dict(actionsAvailable=True,questsAvailable=True),targetRegistry=dict(actionsAvailable=True),references=[r],counts=dict(references=1),referenceSha256='d'*64)))\n";
    auto qc=dc; qc["sourceRoot"]=QUrl::fromLocalFile(sourceRoot).toString(); qc["targetRoot"]=targetRoot;
    if (!write(script,questFixture) || !check(service.startQuestReference(qc) && waitForJob(service)
        && service.hasQuestReport() && service.questReferenceCount()==1 && service.hasPackage()
        && !service.hasPlan() && !service.canStageGeometry(),qPrintable(service.status()))) return 1;
    const auto referenceId=QStringLiteral("qref-111111111111111111111111");
    if (!check(service.findQuestReferences("uid:55000","all").size()==1
        && service.findQuestReferences("aid:20","conflicts").size()==1
        && service.findQuestReferences("sid:100","uid").size()==1
        && service.findQuestReferences("Danger Room","all").size()==1
        && service.findQuestReferences("uid:20","all").isEmpty()
        && service.questDetail(referenceId).contains("X300 Y400 Z3")
        && service.questDetail(referenceId).contains("<b>Inert text</b>")
        && service.questDetail(referenceId).contains("Conditions/rewards: not verified"),"Quest search/detail failed")) return 1;
    service.clearPlan();
    if (!check(!service.hasQuestReport() && service.questReferenceCount()==0 && service.hasPackage()
        && service.questDetail(referenceId).isEmpty(),"Quest result not cleared")) return 1;
    auto invalidQuest=questFixture; invalidQuest.replace("candidatePosition=[300,400,3]","candidatePosition=[301,400,3]");
    if (!write(script,invalidQuest) || !check(service.startQuestReference(qc) && waitForJob(service)
        && !service.hasQuestReport() && service.hasPackage(),"Stale quest position accepted")) return 1;
    invalidQuest=questFixture; invalidQuest.replace("activation='NONE'","activation='ACTIVE'");
    if (!write(script,invalidQuest) || !check(service.startQuestReference(qc) && waitForJob(service)
        && !service.hasQuestReport() && service.hasPackage(),"Active quest report accepted")) return 1;
    invalidQuest=questFixture; invalidQuest.replace("sourceUid=55000","sourceUid=55001");
    if (!write(script,invalidQuest) || !check(service.startQuestReference(qc) && waitForJob(service)
        && !service.hasQuestReport() && service.hasPackage(),"Mismatched UID accepted")) return 1;
    auto badRoot=qc; badRoot["sourceRoot"]=temp.filePath("not present");
    if (!write(script,questFixture) || !check(!service.startQuestReference(badRoot) && service.hasPackage(),"Missing root accepted")) return 1;
    if (!check(service.startQuestReference(qc) && waitForJob(service) && service.hasQuestReport(),"Quest report recovery failed")) return 1;
    // Restore earlier generic package fixture before unrelated tests.
    if (!write(script,packageFixture) || !check(service.startPackage(pc) && waitForJob(service) && service.hasPackage()
        && !service.hasQuestReport(),"Quest state leaked into new package")) return 1;
    const auto assetScript=QDir(repo).filePath("tools/smart-region-assets.py");
    const auto scratch=temp.filePath("asset scratch");
    QDir().mkpath(scratch);
    // Process-boundary fixture, not a native catalogue writer. Real parser
    // and asset binary verification run in BBTK's Python CI.
    const QByteArray assetFixture =
        "import sys,json,pathlib,hashlib\n"
        "a=sys.argv[1:]; assert a[4] in ['--plan','--stage'] and a[5]=='--package' and a[7]=='--target-map' and a[9]=='--target-profile'\n"
        "p=json.loads(pathlib.Path(a[6]).read_text()); assert p['sha256']=='a'*64\n"
        "roles=dict(dat='client.dat',spr='client.spr',otb='items.otb',xml='items.xml')\n"
        "h=lambda b:hashlib.sha256(b).hexdigest()\n"
        "old={k:h(('old '+k).encode()) for k in roles}; new={k:h(('new '+k).encode()) for k in roles}\n"
        "plan=dict(schema=1,phase='read-only-asset-sync-plan',readyToActivate=False,packageSha256=p['sha256'],sourceMapName=pathlib.Path(a[1]).name,targetMapName=pathlib.Path(a[8]).name,newItems=1,newSprites=1,reusedItems=0,candidateHashes=new,targetProfile=dict(files={k:dict(sha256=v) for k,v in old.items()}),assetMapping=[dict(sourceServerId=100,targetServerId=301,sourceClientId=100,targetClientId=201,fingerprint='c'*64,action='APPEND_STATIC_ITEM')],planSha256='d'*64)\n"
        "if a[4]=='--plan': print(json.dumps(plan)); sys.exit(0)\n"
        "assert a[11]=='--scratch-root' and a[13:]==['--expected-plan-sha','d'*64,'--confirm-asset-sync']\n"
        "root=pathlib.Path(a[12])/('assets-'+'1'*32)\n"
        "for sub,prefix in [('backup','old '),('candidate','new ')]:\n"
        " d=root/sub; d.mkdir(parents=True,exist_ok=True)\n"
        " (d/'profile.json').write_text(json.dumps(dict(format='legacy-854-rgb16',**roles)))\n"
        " for k,v in roles.items(): (d/v).write_bytes((prefix+k).encode())\n"
        "print(json.dumps(dict(schema=1,phase='disposable-asset-candidate',readyToActivate=False,transactionId=root.name,directory=str(root),plan=plan,candidateHashes=new,backupHashes=old,manifestSha256='e'*64,sourceRightsConfirmedByOperator=True)))\n";
    auto ac=dc; ac["scratchRoot"]=scratch; ac["confirmAssetSync"]=false;
    if (!write(assetScript,assetFixture) || !check(service.startAssetPlan(ac) && waitForJob(service)
        && service.hasAssetPlan() && service.canStageAssets() && service.hasPackage()
        && service.summary().contains("New items: 1"),qPrintable(service.status()))) return 1;
    if (!check(!service.stageAssets(ac),"Unconfirmed asset staging accepted")) return 1;
    ac["confirmAssetSync"]=true;
    auto changed=ac; changed["targetProfile"]=source;
    if (!check(!service.stageAssets(changed) && !service.hasAssetPlan() && service.hasPackage(),
               "Stale asset profile accepted")) return 1;
    if (!check(service.startAssetPlan(ac) && waitForJob(service) && service.canStageAssets(),"Asset plan recovery failed")) return 1;
    if (!check(service.stageAssets(ac) && waitForJob(service) && !service.candidateProfile().isEmpty()
        && QFileInfo(service.candidateProfile()).isFile() && service.hasPackage()
        && !service.hasAssetPlan() && service.status().contains("NOT activated"),qPrintable(service.status()))) return 1;
    const auto candidate=service.candidateProfile();
    service.clearPlan();
    if (!check(service.candidateProfile().isEmpty() && QFileInfo(candidate).isFile()
        && service.hasPackage(),"Clearing result deleted candidate or retained stale reference")) return 1;
    auto invalidAsset=assetFixture; invalidAsset.replace("newItems=1,newSprites=1","newItems=513,newSprites=1");
    if (!write(assetScript,invalidAsset) || !check(service.startAssetPlan(ac) && waitForJob(service)
        && !service.hasAssetPlan() && service.hasPackage(),"Invalid asset count accepted")) return 1;
    if (!write(assetScript,assetFixture) || !check(service.startAssetPlan(ac) && waitForJob(service) && service.canStageAssets(),"Asset recovery failed")) return 1;
    auto invalidReceipt=assetFixture; invalidReceipt.replace("readyToActivate=False,transactionId","readyToActivate=True,transactionId");
    if (!write(assetScript,invalidReceipt) || !check(service.stageAssets(ac) && waitForJob(service)
        && service.candidateProfile().isEmpty() && service.hasPackage(),"Active asset result accepted")) return 1;
    // QProcess fixture tests the stage/restore boundary; BBTK separately
    // tests actual binary OTBM writes and the rollback engine.
    if (!write(script,planFixture) || !check(service.startPlan(dc) && waitForJob(service)
        && !service.canStageGeometry(),"Overlapping/unresolved plan permitted staging")) return 1;
    const auto geometryScratch=temp.filePath("geometry scratch");
    QDir().mkpath(geometryScratch);
    const QByteArray geometryFixture =
        "import sys,json,pathlib,hashlib\n"
        "a=sys.argv[1:]; h=lambda b:hashlib.sha256(b).hexdigest()\n"
        "dump=lambda p,v:p.write_text(json.dumps(v),encoding='utf-8')\n"
        "if a[0]=='--restore-geometry':\n"
        " tx=pathlib.Path(a[1]); assert a[2]=='--scratch-root' and pathlib.Path(a[3])==tx.parent\n"
        " m=json.loads((tx/'transaction.json').read_text()); root=tx.parent/('restored-'+'3'*32); d=root/'restored'; d.mkdir(parents=True,exist_ok=True)\n"
        " name=m['mapName']; (d/name).write_bytes((tx/'backup'/name).read_bytes())\n"
        " r=dict(schema=m['schema'],status='RESTORED_COPY',readyToActivate=False,transactionId=tx.name,sourceManifestSha256=m['manifestSha256'],restoredFiles=m['backupFiles'],sha256='9'*64); dump(root/'rollback.json',r); print(json.dumps(dict(r,directory=str(root)))); sys.exit(0)\n"
        "assert a[4] in ['--plan-paste','--stage-geometry'] and a[6]=='--target-map' and a[8]=='--target-profile' and a[10:14]==['--anchor','300','400','3']\n"
        "p=json.loads(pathlib.Path(a[5]).read_text()); name=pathlib.Path(a[7]).name; old=pathlib.Path(a[7]).read_bytes(); target=dict(map=dict(name=name,sha256=h(old)),sidecars={})\n"
        "audit=dict(occupiedTiles=0,tileOverlaps=dict(samples=[])); audit.update({k:dict(count=0) for k in ['actorOverlaps','spawnEnvelopeWarnings','townWaypointOverlaps','globalIdCollisionEvidence','opaqueTargetObjects']})\n"
        "plan=dict(schema=1,phase='read-only-paste-plan',status='BLOCKED',readyToImport=False,packageSha256=p['sha256'],source=p['payload']['provenance'],target=target,placement=dict(anchor=[300,400,3],rect=[300,400,301,401],floors=[3,4,5],overlapPolicy='EMPTY_ONLY',selectedTiles=1,occupiedTiles=0,unoccupiedTilePositions=1),destinationAudit=audit,assetSummary={'EQUIVALENT_REMAP':1},unresolvedAssets=0,pendingMetadataCounts={},blockers=['SOURCE_RIGHTS_REVIEW_REQUIRED','COLLISION_AND_FLOORCHANGE_QA_REQUIRED','PASTE_TRANSACTION_NOT_IMPLEMENTED'],planSha256='f'*64)\n"
        "if a[4]=='--plan-paste': print(json.dumps(plan)); sys.exit(0)\n"
        "assert a[14]=='--scratch-root' and a[16:]==['--expected-plan-sha','f'*64,'--confirm-geometry-only','--allow-equivalent-remap']\n"
        "root=pathlib.Path(a[15])/('region-'+'2'*32); b=root/'backup'; c=root/'candidate'; b.mkdir(parents=True,exist_ok=True); c.mkdir(parents=True,exist_ok=True); new=old+b' appended'; (b/name).write_bytes(old); (c/name).write_bytes(new)\n"
        "m=dict(schema='bbtk-disposable-geometry-v1',status='DISPOSABLE_CANDIDATE',readyToActivate=False,transactionId=root.name,mapName=name,packageSha256=p['sha256'],planSha256=plan['planSha256'],anchor=[300,400,3],addedTiles=1,source=plan['source'],target=target,backupFiles={name:h(old)},candidateFiles={name:h(new)},sourceRightsConfirmedByOperator=True,assetPolicy='REUSE_EXISTING_STATIC',assetMapping=[],assetMappingSha256='7'*64,manifestSha256='8'*64)\n"
        "dump(root/'transaction.json',m); print(json.dumps(dict(m,directory=str(root))))\n";
    auto gc=dc; gc["geometryScratch"]=geometryScratch; gc["confirmGeometryOnly"]=false; gc["allowEquivalentRemap"]=true;
    if (!write(script,geometryFixture) || !check(service.startPlan(gc) && waitForJob(service) && service.canStageGeometry(),qPrintable(service.status()))) return 1;
    if (!check(!service.stageGeometry(gc),"Unconfirmed map staging accepted")) return 1;
    gc["confirmGeometryOnly"]=true;
    auto wrongAnchor=gc; wrongAnchor["anchor"]=QVariantList{301,400,3};
    if (!check(!service.stageGeometry(wrongAnchor) && !service.canStageGeometry() && service.hasPackage(),"Stale geometry anchor accepted")) return 1;
    if (!check(service.startPlan(gc) && waitForJob(service) && service.canStageGeometry(),"Geometry plan recovery failed")) return 1;
    auto invalidGeometry=geometryFixture; invalidGeometry.replace("candidateFiles={name:h(new)}","candidateFiles={name:h(old)}");
    if (!write(script,invalidGeometry) || !check(service.stageGeometry(gc) && waitForJob(service)
        && service.candidateMap().isEmpty() && !service.canRestoreGeometry(),"Invalid geometry receipt accepted")) return 1;
    if (!write(script,geometryFixture) || !check(service.startPlan(gc) && waitForJob(service) && service.canStageGeometry(),"Geometry recovery failed")) return 1;
    if (!check(service.stageGeometry(gc) && waitForJob(service) && service.canRestoreGeometry()
        && read(service.candidateMap())=="target marker appended",qPrintable(service.status()))) return 1;
    if (!check(!service.restoreGeometry(false),"Unconfirmed restore accepted")) return 1;
    const auto candidateMap=service.candidateMap();
    if (!check(service.restoreGeometry(true) && waitForJob(service) && !service.restoredMap().isEmpty()
        && read(service.restoredMap())=="target marker" && read(candidateMap)=="target marker appended",
        qPrintable(service.status()))) return 1;
    // Standalone draft authoring: choices are tied to the saved map and
    // catalogue; the current form must match the returned inert review.
    const auto builderScript=QDir(repo).filePath("tools/quest-builder.py");
    const QByteArray builderFixture=
        "import sys,pathlib,json,hashlib\n"
        "a=sys.argv[1:]; assert a[0] in ['--choices','--validate','--export-candidate']\n"
        "mp=pathlib.Path(a[a.index('--map')+1]); assert mp.name=='destination & map.otbm'\n"
        "prov=dict(map=dict(name=mp.name,sha256='a'*64),sidecars={})\n"
        "npc=dict(npcName='Mark',position=[300,400,3]); cat=dict(species={'pikachu':'Pikachu'},items={'1294':dict(name='Stone',kind='material')})\n"
        "if a[0]=='--choices': print(json.dumps(dict(schema=1,phase='quest-builder-choices',readyToActivate=False,map=prov,catalogueSha256='b'*64,catalogue=cat,npc=[npc],omittedNpcPlacements=0))); sys.exit(0)\n"
        "doc=json.loads(pathlib.Path(a[1]).read_text()); q=doc['quests'][0]; assert doc['activation']=='NONE'\n"
        "if a[0]=='--export-candidate':\n"
        " assert a[4:]==['--expected-review-sha','d'*64,'--confirm-test-only']\n"
        " sc='bbtk-quest-candidate-envelope-v1'; payload=dict(schema=sc,status='TEST_ONLY',readyToActivate=False,worldSha256='e'*64,baseDataSha256='f'*64,baseItemsSha256='1'*64,source=prov,reviewSha256='d'*64,draftSha256='c'*64,catalogueSha256='b'*64,runtime=dict(schema='bbtk-custom-quests-runtime-v1',activation='REVIEWED_CANDIDATE',quests=doc['quests']),bindings=[dict(key=q['key'],anchors=dict(start=dict(q['start'],id='mark'),turnIn=dict(q['turnIn'],id='mark')),objectives=[dict(key=o['key'],type=o['type'],exportedPlacementCount=1) for o in q['objectives']])],pending=['TEST_BUILD_ADMISSION'])\n"
        " raw=json.dumps(payload,ensure_ascii=True); print(json.dumps(dict(schema=sc,payloadJson=raw,payloadSha256=hashlib.sha256(raw.encode()).hexdigest()))); sys.exit(0)\n"
        "review=dict(key=q['key'],title=q['title'],start=dict(q['start'],exactPlacements=1,blockers=[]),turnIn=dict(q['turnIn'],exactPlacements=1,blockers=[]),objectives=[dict(key=o['key'],type=o['type'],evidence={},blockers=['RUNTIME_REVIEW']) for o in q['objectives']],status='DRAFT_ONLY',blockers=['QUEST_RUNTIME_NOT_IMPLEMENTED'])\n"
        "print(json.dumps(dict(schema=1,phase='quest-builder-draft-review',readyToActivate=False,draftSha256='c'*64,map=prov,catalogueSha256='b'*64,draft=doc,reviews=[review],counts=dict(quests=1,objectives=1,missingNpcAnchors=0),reviewSha256='d'*64)))\n";
    const QString draft=QStringLiteral(R"json({"schema":"bbtk-quest-drafts-v1","activation":"NONE","quests":[{"key":"bbtk.custom.demo","title":"Demo","start":{"npcName":"Mark","position":[300,400,3]},"turnIn":{"npcName":"Mark","position":[300,400,3]},"objectives":[{"key":"objective-1","type":"hunt"}]}]})json");
    QVariantMap bc{{"repository",repo},{"python","python"},{"targetMap",dest}};
    if (!write(builderScript,builderFixture) || !check(service.startBuilderChoices(bc) && waitForJob(service)
        && service.hasBuilderChoices() && service.builderChoices().value("npc").toList().size()==1
        && !service.hasBuilderReview() && !service.canRestoreGeometry(),qPrintable(service.status()))) return 1;
    if (!check(service.startBuilderReview(bc,draft) && waitForJob(service) && service.hasBuilderReview()
        && service.currentBuilderDraft(draft) && service.builderReviewText().contains("DRAFT ONLY"),qPrintable(service.status()))) return 1;
    QString edited=draft; edited.replace("\"title\":\"Demo\"","\"title\":\"Edited\"");
    if (!check(!service.currentBuilderDraft(edited),"Edited draft retained valid review")) return 1;
    auto wrongBuilder=bc; wrongBuilder["targetMap"]=map;
    if (!check(!service.startBuilderReview(wrongBuilder,draft) && !service.hasBuilderChoices()
        && !service.hasBuilderReview(),"Stale builder target accepted")) return 1;
    if (!check(service.startBuilderChoices(bc) && waitForJob(service) && service.hasBuilderChoices(),"Builder choices recovery failed")) return 1;
    auto activeBuilder=builderFixture; activeBuilder.replace("phase='quest-builder-draft-review',readyToActivate=False","phase='quest-builder-draft-review',readyToActivate=True");
    if (!write(builderScript,activeBuilder) || !check(service.startBuilderReview(bc,draft) && waitForJob(service)
        && !service.hasBuilderReview(),"Active builder result accepted")) return 1;
    auto staleBuilder=builderFixture; staleBuilder.replace("draftSha256='c'*64,map=prov,catalogueSha256='b'*64","draftSha256='c'*64,map=prov,catalogueSha256='e'*64");
    if (!write(builderScript,staleBuilder) || !check(service.startBuilderReview(bc,draft) && waitForJob(service)
        && !service.hasBuilderReview(),"Mismatched builder catalogue accepted")) return 1;
    if (!write(builderScript,builderFixture) || !check(service.startBuilderReview(bc,draft) && waitForJob(service)
        && service.currentBuilderDraft(draft),"Builder review recovery failed")) return 1;
    // Explicit, fresh approval plus exact envelope hash and review identity.
    if (!check(!service.startBuilderExport(bc,draft,false) && !service.startBuilderExport(bc,edited,true)
        && service.currentBuilderDraft(draft),"Unconfirmed/edited export accepted")) return 1;
    auto tampered=builderFixture;tampered.replace("payloadSha256=hashlib.sha256(raw.encode()).hexdigest()","payloadSha256='2'*64");
    if (!write(builderScript,tampered) || !check(service.startBuilderExport(bc,draft,true) && waitForJob(service)
        && !service.hasBuilderCandidate(),"Tampered candidate accepted")) return 1;
    if (!write(builderScript,builderFixture) || !check(service.startBuilderReview(bc,draft) && waitForJob(service)
        && service.currentBuilderDraft(draft),"Candidate review recovery failed")) return 1;
    auto activeExport=builderFixture;activeExport.replace("status='TEST_ONLY',readyToActivate=False","status='TEST_ONLY',readyToActivate=True");
    if (!write(builderScript,activeExport) || !check(service.startBuilderExport(bc,draft,true) && waitForJob(service)
        && !service.hasBuilderCandidate(),"Active candidate accepted")) return 1;
    if (!write(builderScript,builderFixture) || !check(service.startBuilderReview(bc,draft) && waitForJob(service)
        && service.currentBuilderDraft(draft),"Candidate active rejection recovery failed")) return 1;
    auto staleExport=builderFixture;staleExport.replace("source=prov,reviewSha256='d'*64","source=prov,reviewSha256='2'*64");
    if (!write(builderScript,staleExport) || !check(service.startBuilderExport(bc,draft,true) && waitForJob(service)
        && !service.hasBuilderCandidate(),"Stale approval accepted")) return 1;
    if (!write(builderScript,builderFixture) || !check(service.startBuilderReview(bc,draft) && waitForJob(service)
        && service.currentBuilderDraft(draft),"Candidate stale rejection recovery failed")) return 1;
    if (!check(service.startBuilderExport(bc,draft,true) && waitForJob(service) && service.hasBuilderCandidate()
        && service.currentBuilderCandidate(draft) && !service.currentBuilderCandidate(edited)
        && service.builderCandidateSha().size()==64,qPrintable(service.status()))) return 1;
    // Independent temporary directory, separate from the checkout and map.
    QTemporaryDir exportFolder;
    if (!check(exportFolder.isValid() && service.saveBuilderCandidate(edited,exportFolder.path()).isEmpty()
        && service.saveBuilderCandidate(draft,repo).isEmpty()
        && service.saveBuilderCandidate(draft,QFileInfo(dest).absolutePath()).isEmpty(),"Unsafe or stale package save accepted")) return 1;
    const auto exported=service.saveBuilderCandidate(draft,exportFolder.path());
    if (!check(!exported.isEmpty() && QFileInfo(exported).fileName()=="quest-candidate-"+service.builderCandidateSha()+".json"
        && read(exported).contains("bbtk-quest-candidate-envelope-v1")
        && service.saveBuilderCandidate(draft,exportFolder.path()).isEmpty(),"Package file save/overwrite guard failed")) return 1;
    // Actual process boundary; zone contract mirrors BBTK phase 9A.
    const auto zoneScript=QDir(repo).filePath("tools/zone-editor.py");
    const QByteArray zoneFixture=
        "import sys,json,pathlib\n"
        "a=sys.argv[1:]; assert a==['--map',a[1],'--rect','100','200','101','200','--floors','5','7','--review','arena','--operation','add','--key','room']\n"
        "assert pathlib.Path(a[1]).name=='destination & map.otbm'\n"
        "runs=[dict(z=5,y=200,x1=100,x2=100,state='PLAIN',flags=0,nativePzBit=False,decision='OVERLAY_CANDIDATE',blocker=None),dict(z=5,y=200,x1=101,x2=101,state='PROTECTION',flags=1,nativePzBit=True,decision='BLOCKED',blocker='ARENA_CONFLICTS_WITH_NATIVE_PZ'),dict(z=7,y=200,x1=100,x2=101,state='MISSING',flags=None,nativePzBit=None,decision='BLOCKED',blocker='MISSING')]\n"
        "r=dict(schema=1,phase='zone-draft-review',readyToActivate=False,map=dict(map=dict(name=pathlib.Path(a[1]).name,sha256='a'*64),sidecars={}),legacyHeader=dict(version=2,width=1024,height=1024,major=2,minor=22),selection=dict(rect=[100,200,101,200],floors=[5,7]),draft=dict(schema='bbtk-zone-draft-v1',activation='NONE',key='bbtk.zone.room',kind='arena',operation='add',policy='CUSTOM_ARENA_REFERENCE_ONLY'),counts=dict(cells=4,presentTiles=2,states=dict(PLAIN=1,PROTECTION=1,MISSING=2),decisions=dict(OVERLAY_CANDIDATE=1,BLOCKED=3)),floorCounts=[dict(z=5,counts=dict(PLAIN=1,PROTECTION=1)),dict(z=7,counts=dict(MISSING=2))],runs=runs,blockingTiles=dict(ARENA_CONFLICTS_WITH_NATIVE_PZ=1,MISSING=2),blockerEvidence=dict(count=3,samples=[dict(position=[101,200,5],code='ARENA_CONFLICTS_WITH_NATIVE_PZ',flags=1),dict(position=[100,200,7],code='MISSING',flags=None),dict(position=[101,200,7],code='MISSING',flags=None)],truncated=False),pending=['ZONE_WRITER_NOT_IMPLEMENTED'],limits=[],reviewSha256='b'*64)\n"
        "print(json.dumps(r))\n";
    const QVariantMap zc{{"repository",repo},{"python","python"},{"targetMap",dest},{"rect",QVariantList{100,200,101,200}},
        {"floors",QVariantList{5,7}},{"kind","arena"},{"operation","add"},{"key","room"}};
    if(!write(zoneScript,zoneFixture))return 1;
    auto zbad=zc;zbad["floors"]=QVariantList{7,5};
    if(!check(!service.startZoneReview(zbad)&&!service.hasZoneReport(),"Unsorted floors accepted"))return 1;
    zbad=zc;zbad["operation"]="remove";
    if(!check(!service.startZoneReview(zbad)&&!service.hasZoneReport(),"Unimplemented overlay removal accepted"))return 1;
    zbad=zc;zbad["rect"]=QVariantList{0,0,300,300};
    if(!check(!service.startZoneReview(zbad)&&!service.hasZoneReport(),"Zone cell budget ignored"))return 1;
    if(!check(service.startZoneReview(zc)&&waitForJob(service)&&service.hasZoneReport()
       &&service.currentZoneReport(zc)&&service.zoneRuns(5).size()==2&&service.zoneRuns(6).isEmpty()
       &&service.zoneRuns(7).size()==1&&service.zoneCounts().value("cells").toInt()==4,qPrintable(service.status())))return 1;
    zbad=zc;zbad["key"]="edited-room";
    if(!check(!service.currentZoneReport(zbad)&&!service.copyZoneReview(zbad),"Edited form accepted stale review"))return 1;
    auto wrongZone=zoneFixture;wrongZone.replace("readyToActivate=False","readyToActivate=True");
    if(!write(zoneScript,wrongZone)||!check(service.startZoneReview(zc)&&waitForJob(service)&&!service.hasZoneReport(),"Active zone report accepted"))return 1;
    wrongZone=zoneFixture;wrongZone.replace("x1=100,x2=101,state='MISSING'","x1=101,x2=101,state='MISSING'");
    if(!write(zoneScript,wrongZone)||!check(service.startZoneReview(zc)&&waitForJob(service)&&!service.hasZoneReport(),"Incomplete zone coverage accepted"))return 1;
    wrongZone=zoneFixture;wrongZone.replace("decision='BLOCKED',blocker='ARENA_CONFLICTS_WITH_NATIVE_PZ'","decision='OVERLAY_CANDIDATE',blocker=None");
    if(!write(zoneScript,wrongZone)||!check(service.startZoneReview(zc)&&waitForJob(service)&&!service.hasZoneReport(),"Arena erased native PZ conflict"))return 1;
    if(!write(zoneScript,zoneFixture)||!check(service.startZoneReview(zc)&&waitForJob(service)&&service.hasZoneReport(),"Zone recovery failed"))return 1;
    if(!check(!service.canStageZone()&&!service.stageZone(zc,geometryScratch,true),
        "Arena draft permitted native PZ write"))return 1;
    // Independent scratch (outside the target/checkout directory). Real
    // Python backend exercises the binary patch; this fixture verifies the
    // Qt process args, receipt identity, source/candidate hashes and restore.
    QTemporaryDir pzScratch;
    if(!pzScratch.isValid())return 1;
    const QByteArray pzFixture=
        "import sys,json,pathlib,hashlib,uuid\n"
        "a=sys.argv[1:]; h=lambda b:hashlib.sha256(b).hexdigest()\n"
        "dump=lambda p,v:p.write_text(json.dumps(v),encoding='utf-8')\n"
        "if a[0]=='--restore-protection':\n"
        " tx=pathlib.Path(a[1]); assert a[2]=='--scratch-root' and pathlib.Path(a[3])==tx.parent and a[4:]==['--confirm-protection-only']\n"
        " m=json.loads((tx/'transaction.json').read_text(encoding='utf-8')); root=tx.parent/('restored-'+uuid.uuid4().hex); d=root/'restored'; d.mkdir(parents=True)\n"
        " name=m['mapName']; (d/name).write_bytes((tx/'backup'/name).read_bytes())\n"
        " r=dict(schema=m['schema'],status='RESTORED_COPY',readyToActivate=False,transactionId=tx.name,sourceManifestSha256=m['manifestSha256'],restoredFiles=m['backupFiles'],sha256='9'*64); dump(root/'rollback.json',r); print(json.dumps(dict(r,directory=str(root)))); sys.exit(0)\n"
        "stage=a[0]=='--stage-protection'; mp=pathlib.Path(a[a.index('--map')+1]); name=mp.name; old=mp.read_bytes()\n"
        "assert name=='destination & map.otbm'\n"
        "if stage: assert a[1]=='--map' and a[3:13]==['--rect','100','200','101','200','--floors','5','7','--operation','add']\n"
        "else: assert a[2:]==['--rect','100','200','101','200','--floors','5','7','--review','protection','--operation','add','--key','room']\n"
        "source=dict(map=dict(name=name,sha256=h(old)),sidecars={}); sel=dict(rect=[100,200,101,200],floors=[5,7]); draft=dict(schema='bbtk-zone-draft-v1',activation='NONE',key='bbtk.zone.room',kind='protection',operation='add',policy='LEGACY_PZ_BIT_ONLY')\n"
        "runs=[dict(z=z,y=200,x1=100,x2=101,state='PLAIN',flags=0,nativePzBit=False,decision='SET_PZ_BIT',blocker=None) for z in [5,7]]\n"
        "r=dict(schema=1,phase='zone-draft-review',readyToActivate=False,map=source,legacyHeader=dict(version=2,width=1024,height=1024,major=2,minor=22),selection=sel,draft=draft,counts=dict(cells=4,presentTiles=4,states=dict(PLAIN=4),decisions=dict(SET_PZ_BIT=4)),floorCounts=[dict(z=z,counts=dict(PLAIN=2)) for z in [5,7]],runs=runs,blockingTiles={},blockerEvidence=dict(count=0,samples=[],truncated=False),pending=['ZONE_WRITER_NOT_IMPLEMENTED'],limits=[],reviewSha256='b'*64)\n"
        "if not stage: print(json.dumps(r)); sys.exit(0)\n"
        "assert a[13:16]==['--key','room','--scratch-root'] and a[17:]==['--expected-review-sha','b'*64,'--confirm-protection-only']\n"
        "root=pathlib.Path(a[16])/('region-'+uuid.uuid4().hex); b=root/'backup'; c=root/'candidate'; b.mkdir(parents=True); c.mkdir(parents=True); new=old+b' pz-only'; (b/name).write_bytes(old); (c/name).write_bytes(new)\n"
        "m=dict(schema='bbtk-disposable-geometry-v1',transactionKind='PROTECTION_ZONE',status='DISPOSABLE_CANDIDATE',readyToActivate=False,transactionId=root.name,mapName=name,zoneReviewSha256=r['reviewSha256'],candidateReviewSha256='7'*64,selection=sel,zoneDraft=draft,changedTiles=4,unchangedTiles=0,target=source,backupFiles={name:h(old)},candidateFiles={name:h(new)},manifestSha256='8'*64,limits=[])\n"
        "dump(root/'transaction.json',m); print(json.dumps(dict(m,directory=str(root))))\n";
    auto pzConfig=zc;pzConfig["kind"]="protection";
    if(!write(zoneScript,pzFixture)||!check(service.startZoneReview(pzConfig)&&waitForJob(service)&&service.canStageZone(),qPrintable(service.status())))return 1;
    auto editedPz=pzConfig;editedPz["key"]="changed";
    if(!check(!service.stageZone(pzConfig,pzScratch.path(),false)&&!service.stageZone(editedPz,pzScratch.path(),true)
        &&service.canStageZone(),"Unconfirmed/stale PZ stage accepted"))return 1;
    if(!check(!service.stageZone(pzConfig,temp.path(),true)&&!service.canRestoreZone(),"Unsafe scratch accepted"))return 1;
    if(!check(service.startZoneReview(pzConfig)&&waitForJob(service)&&service.canStageZone(),"PZ review recovery failed"))return 1;
    auto invalidPz=pzFixture;invalidPz.replace("changedTiles=4,unchangedTiles=0","changedTiles=3,unchangedTiles=1");
    if(!write(zoneScript,invalidPz)||!check(service.stageZone(pzConfig,pzScratch.path(),true)&&waitForJob(service)
        &&!service.canRestoreZone()&&service.zoneCandidateMap().isEmpty(),"Mismatched PZ count accepted"))return 1;
    if(!write(zoneScript,pzFixture)||!check(service.startZoneReview(pzConfig)&&waitForJob(service)&&service.canStageZone(),"PZ receipt recovery failed"))return 1;
    if(!check(service.stageZone(pzConfig,pzScratch.path(),true)&&waitForJob(service)&&service.canRestoreZone()
        &&!service.canRestoreGeometry()&&read(service.zoneCandidateMap())=="target marker pz-only",qPrintable(service.status())))return 1;
    const auto pzCandidate=service.zoneCandidateMap();
    if(!check(!service.restoreZone(false),"Unconfirmed PZ restore accepted"))return 1;
    auto invalidUndo=pzFixture;invalidUndo.replace("sourceManifestSha256=m['manifestSha256']","sourceManifestSha256='0'*64");
    if(!write(zoneScript,invalidUndo)||!check(service.restoreZone(true)&&waitForJob(service)
        &&service.zoneRestoredMap().isEmpty()&&service.canRestoreZone(),"Invalid PZ rollback accepted or retry lost"))return 1;
    if(!write(zoneScript,pzFixture)||!check(service.restoreZone(true)&&waitForJob(service)
        &&read(service.zoneRestoredMap())=="target marker"&&read(pzCandidate)=="target marker pz-only",
        qPrintable(service.status())))return 1;
    // Exact brush mask must not be widened into a rectangle, including
    // after all painted cells have been erased.
    auto painted=pzConfig;
    painted["brushActive"]=true;
    painted["brushRuns"]=QVariantList{QVariant(QVariantList{5,200,100,100}),QVariant(QVariantList{7,200,101,101})};
    auto emptyPaint=painted;emptyPaint["brushRuns"]=QVariantList{};
    auto badPaint=painted;badPaint["brushRuns"]=QVariantList{QVariant(QVariantList{5,200,100,101}),QVariant(QVariantList{5,200,101,101})};
    if(!check(!service.startZoneReview(emptyPaint)&&!service.startZoneReview(badPaint),"Empty/overlapping brush admitted"))return 1;
    const QByteArray brushFixture=
        "import sys,json,pathlib,hashlib\n"
        "a=sys.argv[1:]; assert a[a.index('--brush')+1]=='5,200,100,100;7,200,101,101' and a[a.index('--review')+1]=='protection'\n"
        "mp=pathlib.Path(a[a.index('--map')+1]); sel=dict(rect=[100,200,101,200],floors=[5,7],brushRuns=[[5,200,100,100],[7,200,101,101]])\n"
        "runs=[dict(z=z,y=y,x1=x,x2=b,state='PLAIN',flags=0,nativePzBit=False,decision='SET_PZ_BIT',blocker=None) for z,y,x,b in sel['brushRuns']]\n"
        "r=dict(schema=1,phase='zone-draft-review',readyToActivate=False,map=dict(map=dict(name=mp.name,sha256=hashlib.sha256(mp.read_bytes()).hexdigest()),sidecars={}),legacyHeader=dict(version=2,width=1024,height=1024,major=2,minor=22),selection=sel,draft=dict(schema='bbtk-zone-draft-v1',activation='NONE',key='bbtk.zone.room',kind='protection',operation='add',policy='LEGACY_PZ_BIT_ONLY'),counts=dict(cells=2,presentTiles=2,states=dict(PLAIN=2),decisions=dict(SET_PZ_BIT=2)),floorCounts=[dict(z=z,counts=dict(PLAIN=1)) for z in [5,7]],runs=runs,blockingTiles={},blockerEvidence=dict(count=0,samples=[],truncated=False),pending=['ZONE_WRITER_NOT_IMPLEMENTED'],limits=[],reviewSha256='b'*64)\n"
        "print(json.dumps(r))\n";
    if(!write(zoneScript,brushFixture)||!check(service.startZoneReview(painted)&&waitForJob(service)&&service.hasZoneReport()
        &&service.canStageZone()&&service.zoneCounts().value("cells").toInt()==2&&service.zoneRuns(5).size()==1
        &&service.zoneRuns(7).size()==1,qPrintable(service.status())))return 1;
    auto widerBrush=brushFixture;widerBrush.replace("print(json.dumps(r))","runs[0]['x2']=101; print(json.dumps(r))");
    if(!write(zoneScript,widerBrush)||!check(service.startZoneReview(painted)&&waitForJob(service)&&!service.hasZoneReport(),
        "Unpainted cells included in brush response"))return 1;
    // Zone Library bridge: inspect a bounded previous file, verify exact rows,
    // remove explicitly and save a new immutable artifact; export remains inert.
    const auto zoneLibScript=QDir(repo).filePath("tools/zone-library.py");
    const auto zoneExportScript=QDir(repo).filePath("tools/zone-candidate.py");
    const auto zoneLibInput=pzScratch.filePath("prior & zones.json");
    const QByteArray zoneLibJson=R"json({"schema":"bbtk-zone-library-v1","status":"REVIEWED_CANDIDATE","readyToActivate":false,"source":{"map":{"name":"destination & map.otbm","sha256":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"},"sidecars":{}},"zones":[{"key":"bbtk.zone.room","kind":"no-landing","policy":"BLOCK_FLY_LANDING_ONLY","rect":[100,200,101,200],"floors":[5,7],"reviewSha256":"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"}],"librarySha256":"cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc"})json";
    const QByteArray zoneLibFixture=
        "import sys,json,pathlib,hashlib\n"
        "a=sys.argv[1:]; lib=json.loads(pathlib.Path(a[a.index('--library')+1]).read_text(encoding='utf-8')); assert pathlib.Path(a[a.index('--map')+1]).name=='destination & map.otbm'\n"
        "if a[0]=='--inspect': assert len(a)==5; print(json.dumps(lib)); sys.exit(0)\n"
        "assert a[a.index('--expected-library-sha')+1]==lib['librarySha256']\n"
        "if a[0]=='--remove':\n"
        " assert a[a.index('--key')+1]=='room' and '--confirm-candidate-only' in a; lib['zones']=[]; lib['librarySha256']='d'*64; print(json.dumps(lib)); sys.exit(0)\n"
        "assert '--confirm-test-only' in a and '--repository' in a\n"
        "schema='bbtk-zone-candidate-envelope-v1'; p=dict(schema=schema,status='TEST_ONLY',readyToActivate=False,worldSha256='e'*64,librarySha256=lib['librarySha256'],source=lib['source'],runtime=dict(schema='bbtk-no-landing-runtime-v1',activation='REVIEWED_CANDIDATE',zones=[{k:r[k] for k in ('key','rect','floors')} for r in lib['zones']]),excludedArenaKeys=[],pending=['TEST_BUILD_ADMISSION'])\n"
        "raw=json.dumps(p); print(json.dumps(dict(schema=schema,payloadJson=raw,payloadSha256=hashlib.sha256(raw.encode()).hexdigest())))\n";
    const auto libSha=QString(64,'c');
    if(!write(zoneLibInput,zoneLibJson)||!write(zoneLibScript,zoneLibFixture)||!write(zoneExportScript,zoneLibFixture))return 1;
    if(!check(service.startZoneLibraryJob(zc,"inspect",zoneLibInput,"","",false)&&waitForJob(service)
        &&service.zoneArtifactIsLibrary()&&service.zoneArtifactSha()==libSha&&service.zoneLibraryRows().size()==1,qPrintable(service.status())))return 1;
    if(!check(!service.startZoneLibraryJob(zc,"remove",zoneLibInput,libSha,"room",false)
        &&!service.startZoneLibraryJob(zc,"remove",zoneLibInput,QString(64,'0'),"room",true),"Unconfirmed/stale zone removal accepted"))return 1;
    if(!check(service.startZoneLibraryJob(zc,"remove",zoneLibInput,libSha,"room",true)&&waitForJob(service)
        &&service.zoneArtifactIsLibrary()&&service.zoneLibraryRows().isEmpty(),qPrintable(service.status())))return 1;
    const auto newLibrary=service.saveZoneArtifact(pzScratch.path());
    if(!check(!newLibrary.isEmpty()&&read(zoneLibInput)==zoneLibJson&&service.saveZoneArtifact(pzScratch.path()).isEmpty()
        &&service.saveZoneArtifact(repo).isEmpty(),"Zone library immutable save guard failed"))return 1;
    if(!check(service.startZoneLibraryJob(zc,"export",zoneLibInput,libSha,"",true)&&waitForJob(service)
        &&service.hasZoneArtifact()&&!service.zoneArtifactIsLibrary()&&service.zoneArtifactSha().size()==64,qPrintable(service.status())))return 1;
    const auto newPackage=service.saveZoneArtifact(pzScratch.path());
    if(!check(!newPackage.isEmpty()&&read(newPackage).contains("bbtk-zone-candidate-envelope-v1"),"Zone package save failed"))return 1;
    // Explicit Arena opt-in, including an Arena-only library. Reject a v1
    // response when the caller requested v2, and reject mismatched geometry.
    const auto arenaLibInput=pzScratch.filePath("arena-only.json");
    QByteArray arenaLibJson=zoneLibJson;
    arenaLibJson.replace("\"kind\":\"no-landing\"","\"kind\":\"arena\"");
    arenaLibJson.replace("BLOCK_FLY_LANDING_ONLY","CUSTOM_ARENA_REFERENCE_ONLY");
    const QByteArray arenaExportFixture=
        "import sys,json,pathlib,hashlib\n"
        "a=sys.argv[1:]; assert '--include-arena' in a and '--confirm-test-only' in a\n"
        "lib=json.loads(pathlib.Path(a[a.index('--library')+1]).read_text(encoding='utf-8')); assert lib['librarySha256']==a[a.index('--expected-library-sha')+1]\n"
        "schema='bbtk-zone-candidate-envelope-v1'; p=dict(schema=schema,status='TEST_ONLY',readyToActivate=False,worldSha256='e'*64,librarySha256=lib['librarySha256'],source=lib['source'],runtime=dict(schema='bbtk-zone-runtime-v2',activation='REVIEWED_CANDIDATE',zones=[],arenas=[{k:r[k] for k in ('key','rect','floors')} for r in lib['zones']]),excludedArenaKeys=[],pending=['TEST_BUILD_ADMISSION','ARENA_PRACTICE_QA'])\n"
        "raw=json.dumps(p); print(json.dumps(dict(schema=schema,payloadJson=raw,payloadSha256=hashlib.sha256(raw.encode()).hexdigest())))\n";
    if(!write(arenaLibInput,arenaLibJson)||!write(zoneExportScript,arenaExportFixture))return 1;
    if(!check(!service.startZoneLibraryJob(zc,"export-arena",arenaLibInput,libSha,"",false)
        &&service.startZoneLibraryJob(zc,"export-arena",arenaLibInput,libSha,"",true)&&waitForJob(service)
        &&service.hasZoneArtifact()&&!service.zoneArtifactIsLibrary(),qPrintable(service.status())))return 1;
    const auto arenaPackage=service.saveZoneArtifact(pzScratch.path());
    if(!check(!arenaPackage.isEmpty()&&read(arenaPackage).contains("bbtk-zone-runtime-v2"),"Arena export save failed"))return 1;
    // v2 library / v3 runtime preserve exact painted intervals.
    QByteArray maskLib=arenaLibJson;
    maskLib.replace("bbtk-zone-library-v1","bbtk-zone-library-v2");
    maskLib.replace("\"floors\":[5,7]","\"floors\":[5,7],\"brushRuns\":[[5,200,100,100],[7,200,101,101]]");
    const auto maskLibInput=pzScratch.filePath("painted-arena.json");
    QByteArray maskExport=arenaExportFixture;
    maskExport.replace("bbtk-zone-runtime-v2","bbtk-zone-runtime-v3");
    maskExport.replace("('key','rect','floors')","('key','rect','floors','brushRuns')");
    if(!write(maskLibInput,maskLib)||!write(zoneExportScript,maskExport)
        ||!check(service.startZoneLibraryJob(zc,"export-arena",maskLibInput,libSha,"",true)
        &&waitForJob(service)&&service.hasZoneArtifact(),qPrintable(service.status())))return 1;
    auto missingMask=maskExport;missingMask.replace("('key','rect','floors','brushRuns')","('key','rect','floors')");
    if(!write(zoneExportScript,missingMask)||!check(service.startZoneLibraryJob(zc,"export-arena",maskLibInput,libSha,"",true)
        &&waitForJob(service)&&!service.hasZoneArtifact(),"Brush widened to rectangle on export"))return 1;
    auto wrongArena=arenaExportFixture;wrongArena.replace("bbtk-zone-runtime-v2","bbtk-no-landing-runtime-v1");
    if(!write(zoneExportScript,wrongArena)||!check(service.startZoneLibraryJob(zc,"export-arena",arenaLibInput,libSha,"",true)
        &&waitForJob(service)&&!service.hasZoneArtifact(),"Legacy payload accepted for explicit Arena export"))return 1;
    auto wrongLibraryFixture=zoneLibFixture;wrongLibraryFixture.replace("lib['zones']=[]","lib['zones']=lib['zones']");
    if(!write(zoneLibScript,wrongLibraryFixture)||!check(service.startZoneLibraryJob(zc,"remove",zoneLibInput,libSha,"room",true)
        &&waitForJob(service)&&!service.hasZoneArtifact(),"Mismatched library mutation accepted"))return 1;
    service.clearReport();
    return check(!service.hasZoneArtifact() && !service.canStageZone() && !service.canRestoreZone() && service.zoneCandidateMap().isEmpty()
                 && service.zoneRestoredMap().isEmpty() && read(pzCandidate)=="target marker pz-only"
                 && !service.hasZoneReport() && service.zoneRuns(5).isEmpty() && !service.hasBuilderCandidate() && service.builderCandidateSha().isEmpty()
                 && !service.hasBuilderChoices() && !service.hasBuilderReview()
                 && !service.hasPackage() && !service.hasReport() && !service.hasPlan() && !service.canRestoreGeometry()
                 && service.candidateMap().isEmpty() && service.restoredMap().isEmpty()
                 && read(candidateMap)=="target marker appended" && read(map)==marker
                 && read(dest)=="target marker" && read(source)=="{}" && read(target)=="{}",
                 "Transaction cleanup or source/target immutability failed") ? 0 : 1;
}
