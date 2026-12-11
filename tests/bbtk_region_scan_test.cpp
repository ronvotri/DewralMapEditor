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
    service.clearReport();
    return check(!service.hasPackage() && !service.hasReport() && read(map)==marker
                 && read(source)=="{}" && read(target)=="{}","Package cleanup or source immutability failed") ? 0 : 1;
}
