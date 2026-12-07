#include "bbtkmapsync.h"
#include "documentmanager.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QStandardPaths>
#include <QSettings>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QJsonDocument>
#include <QJsonArray>
#include <QEventLoop>
#include <QTimer>
#include <cstdio>

static bool check(bool ok,const char *message) {
    if (!ok) std::fprintf(stderr,"%s\n",message);
    return ok;
}
static bool write(const QString &file,const QByteArray &bytes) {
    QDir().mkpath(QFileInfo(file).absolutePath());
    QFile output(file);
    return output.open(QIODevice::WriteOnly) && output.write(bytes) == bytes.size();
}
static bool waitForJob(BbtkMapSync &service) {
    QEventLoop loop;
    QTimer timer; timer.setSingleShot(true);
    QObject::connect(&service,&BbtkMapSync::busyChanged,&loop,[&] { if (!service.busy()) loop.quit(); });
    QObject::connect(&timer,&QTimer::timeout,&loop,&QEventLoop::quit);
    timer.start(10000);
    if (service.busy()) loop.exec();
    return !service.busy() && timer.isActive();
}
int main(int argc,char **argv) {
    QCoreApplication app(argc,argv);
    QStandardPaths::setTestModeEnabled(true);
    QTemporaryDir temp;
    if (!check(temp.isValid(),"Temporary directory")) return 1;
    QCoreApplication::setOrganizationName("BBTK-Test");
    QCoreApplication::setApplicationName(QFileInfo(temp.path()).fileName());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,temp.path());
    qputenv("DME_RECOVERY_DIR",temp.filePath("recovery").toUtf8());
    const QString repo=temp.filePath("repo & spaces"), source=temp.filePath("original"), editable=temp.filePath("editable/map & one.otbm");
    const QString script=QDir(repo).filePath("tools/map-sync.py");
    if (!write(script,"import sys,json\nfrom pathlib import Path\nPath(__file__).with_name('args.json').write_text(json.dumps(sys.argv),encoding='utf8')\nprint(json.dumps({'runtimeWritten':False,'runtimeReady':False,'report':''}))\n")
        || !write(QDir(source).filePath("data/items/items.otb"),"marker")
        || !write(QDir(source).filePath("data/world/poke.otbm"),"baseline-marker")) return 1;
    DocumentManager documents;
    documents.configureAutosave(false,1);
    BbtkMapSync service(&documents);
    if (!check(!service.start("sync",{}) && !service.saveEditableMap({}) && !service.busy(),"Unsafe/unconfigured action accepted")) return 1;
    auto *map=documents.current();
    QDir().mkpath(QFileInfo(editable).absolutePath());
    if (!map->newMap(64,64,854,2,22) || !map->addItem(10,10,7,1000) || !map->saveFile(editable)) return 1;
    const QVariantMap configuration{{"repository",repo},{"source",source},{"backups",temp.filePath("backups")},
        {"analysis",temp.filePath("analysis")},{"python",QStringLiteral("python")}};
    if (!check(service.start("analyze",configuration) && waitForJob(service),"Python process did not finish")
        || !check(service.status().startsWith("Analysis complete"),qPrintable(service.log()))) return 1;
    QFile arguments(QDir(repo).filePath("tools/args.json"));
    if (!arguments.open(QIODevice::ReadOnly)) return 1;
    const auto values=QJsonDocument::fromJson(arguments.readAll()).array();
    if (!check(values.size()>5 && values[1].toString()=="analyze" && values[2].toString()=="--map"
        && values[3].toString()==editable,"Paths with spaces/ampersands were not passed as exact argv")) return 1;
    if (!write(script,"import json\nprint(json.dumps({'status':'BLOCKED','runtimeWritten':False,'runtimeReady':False,'report':''}))\n")
        || !check(service.start("analyze",configuration) && waitForJob(service)
            && service.status().startsWith("BLOCKED:"),"A completed analysis with blockers was displayed as successful")) return 1;
    if (!write(script,"import json\nprint(json.dumps({'status':'PASS','runtimeWritten':False,'runtimeReady':False,'report':''}))\n")
        || !check(service.start("build-test",configuration) && waitForJob(service)
            && service.status().startsWith("BLOCKED:"),"Unverified build was accepted")) return 1;
    if (!write(script,"import sys,json\nfrom pathlib import Path\nPath(__file__).with_name('build-args.json').write_text(json.dumps(sys.argv),encoding='utf8')\nprint(json.dumps({'status':'PASS','runtimeWritten':False,'stagedRuntimeWritten':True,'runtimeReady':True,'report':''}))\n")
        || !check(service.start("build-test",configuration) && waitForJob(service)
            && service.status().startsWith("Build Test passed"),"Verified isolated build result was rejected")) return 1;
    QFile buildArguments(QDir(repo).filePath("tools/build-args.json"));
    if (!buildArguments.open(QIODevice::ReadOnly)) return 1;
    const auto buildValues=QJsonDocument::fromJson(buildArguments.readAll()).array();
    if (!check(buildValues[1].toString()=="build-test" && buildValues[3].toString()==editable,
        "Build Test argv lost command or editable map path")) return 1;
    if (!map->addItem(11,10,7,1000)) return 1;
    if (!check(!service.start("analyze",configuration),"Unsaved map accepted")) return 1;
    QVariantMap protectedBaseline=configuration;
    protectedBaseline.insert("baseline",editable);
    if (!check(!service.saveEditableMap(protectedBaseline) && map->isDirty(),
        "Configured baseline outside Original Source was overwritten")) return 1;
    if (!check(service.saveEditableMap(configuration),"Editable copy save rejected")) return 1;
    const QString originalMap=QDir(source).filePath("data/world/poke.otbm");
    if (!map->saveFile(originalMap)) return 1; // Test fixture only, not a user source.
    if (!map->addItem(12,10,7,1000)) return 1;
    if (!check(!service.saveEditableMap(configuration) && map->isDirty(),"Original Source save was not blocked")) return 1;
    documents.markCleanShutdown();
    return 0;
}
