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
#include <QElapsedTimer>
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
static void processFor(int milliseconds) {
    QEventLoop loop;
    QTimer::singleShot(milliseconds,&loop,&QEventLoop::quit);
    loop.exec();
}
static bool waitForActivation(BbtkMapSync &service,const QString &file,const QByteArray &expected) {
    QElapsedTimer elapsed; elapsed.start();
    while (elapsed.elapsed() < 10000) {
        processFor(25);
        QFile input(file);
        if (input.open(QIODevice::ReadOnly) && input.readAll() == expected && !service.busy()
            && service.status().startsWith("Local test runtime ready")) return true;
    }
    QFile input(file);
    if (input.open(QIODevice::ReadOnly)) std::fprintf(stderr,"Actual activation jobs: %s\n",input.readAll().constData());
    std::fprintf(stderr,"Activation status: %s\nWorker output: %s\n",qPrintable(service.status()),qPrintable(service.log()));
    return false;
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
    const QString originalMap=QDir(source).filePath("data/world/poke.otbm");
    QFile::remove(originalMap); // Replace only this test's temporary marker.
    if (!map->saveFile(originalMap) || !map->saveFile(editable)) return 1;
    QFile originalInput(originalMap);
    if (!originalInput.open(QIODevice::ReadOnly)) return 1;
    const QByteArray originalBytes=originalInput.readAll(); originalInput.close();
    const QVariantMap configuration{{"repository",repo},{"source",source},{"backups",temp.filePath("backups")},
        {"analysis",temp.filePath("analysis")},{"python",QStringLiteral("python")}};
    if (!check(service.configureReadOnlyRoots(configuration),"Source protection configuration failed")) return 1;
    QVariantMap unavailableSource=configuration;
    unavailableSource.insert("source",temp.filePath("temporarily-unavailable"));
    if (!check(!service.configureReadOnlyRoots(unavailableSource) && OtbmReader::isWriteProtected(originalMap),
        "A partial/unavailable source path disabled existing protection")) return 1;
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
    if (!check(buildValues[buildValues.size()-2].toString()=="--policy"
        && buildValues.last().toString()=="lossless-editor-save-v1", "Default import policy lost")) return 1;
    buildArguments.close();
    QVariantMap placementConfiguration=configuration;
    placementConfiguration.insert("policy","monster-placement-v1");
    if (!check(service.start("build-test",placementConfiguration) && waitForJob(service),"Placement build did not finish")) return 1;
    if (!buildArguments.open(QIODevice::ReadOnly)) return 1;
    const auto placementValues=QJsonDocument::fromJson(buildArguments.readAll()).array();
    buildArguments.close();
    if (!check(placementValues.last().toString()=="monster-placement-v1", "Explicit placement policy was not forwarded")) return 1;
    placementConfiguration.insert("policy","ground-extension-v1");
    if (!check(service.start("build-test",placementConfiguration) && waitForJob(service),"Ground build did not finish")) return 1;
    if (!buildArguments.open(QIODevice::ReadOnly)) return 1;
    const auto groundValues=QJsonDocument::fromJson(buildArguments.readAll()).array();
    buildArguments.close();
    if (!check(groundValues.last().toString()=="ground-extension-v1", "Ground policy was not forwarded")) return 1;
    placementConfiguration.insert("policy","ground-and-monsters-v1");
    if (!check(service.start("build-test",placementConfiguration) && waitForJob(service),"Combined build did not finish")) return 1;
    if (!buildArguments.open(QIODevice::ReadOnly)) return 1;
    const auto combinedValues=QJsonDocument::fromJson(buildArguments.readAll()).array();
    buildArguments.close();
    if (!check(combinedValues.last().toString()=="ground-and-monsters-v1", "Combined policy was not forwarded")) return 1;
    placementConfiguration.insert("policy","source-monsters-v1");
    if (!check(service.start("build-test",placementConfiguration) && waitForJob(service),"Source-copy build did not finish")) return 1;
    if (!buildArguments.open(QIODevice::ReadOnly)) return 1;
    const auto sourceCopyValues=QJsonDocument::fromJson(buildArguments.readAll()).array();
    buildArguments.close();
    if (!check(sourceCopyValues.last().toString()=="source-monsters-v1", "Source-copy policy was not forwarded")) return 1;
    placementConfiguration.insert("policy","studio-actors-v2");
    if (!check(service.start("build-test",placementConfiguration) && waitForJob(service),"Studio authored actor build did not finish")) return 1;
    if (!buildArguments.open(QIODevice::ReadOnly)) return 1;
    const auto studioValues=QJsonDocument::fromJson(buildArguments.readAll()).array();
    buildArguments.close();
    if (!check(studioValues.last().toString()=="studio-actors-v2", "Studio policy was not forwarded")) return 1;
    placementConfiguration.insert("policy","studio-world-v3");
    if (!check(service.start("build-test",placementConfiguration) && waitForJob(service),"Studio terrain build did not finish")) return 1;
    if (!buildArguments.open(QIODevice::ReadOnly)) return 1;
    const auto worldValues=QJsonDocument::fromJson(buildArguments.readAll()).array();
    buildArguments.close();
    if (!check(worldValues.last().toString()=="studio-world-v3", "Studio terrain policy was not forwarded")) return 1;
    placementConfiguration.insert("policy","allow-any-edit");
    if (!check(!service.start("build-test",placementConfiguration) && !service.busy(),"Unknown import policy started a process")) return 1;
    const QString automaticLog=QDir(repo).filePath("tools/automatic-jobs.txt");
    if (!write(script,"import json\nfrom pathlib import Path\np=Path(__file__).with_name('automatic-jobs.txt')\nwith p.open('ab') as f: f.write(b'build\\n')\nprint(json.dumps({'status':'PASS','runtimeWritten':False,'stagedRuntimeWritten':True,'runtimeReady':True,'report':''}))\n")) return 1;
    if (!map->saveFile(editable)) return 1;
    processFor(850);
    if (!check(!QFileInfo::exists(automaticLog),"Save unexpectedly started a build without opt-in")) return 1;
    QVariantMap automaticConfiguration=configuration;
    automaticConfiguration.insert("autoBuild",true);
    service.configureAutomaticBuild(automaticConfiguration);
    if (!map->saveFile(editable) || !map->saveFile(editable)) return 1;
    processFor(850);
    if (!check(waitForJob(service),"Automatic build did not finish")) return 1;
    QFile automaticJobs(automaticLog);
    if (!automaticJobs.open(QIODevice::ReadOnly)) return 1;
    if (!check(automaticJobs.readAll()=="build\n","Repeated Save did not coalesce into one isolated build")) return 1;
    automaticJobs.close();
    if (!map->saveFile(editable)) return 1;
    service.cancel(); // Cancel also removes a pending job before it starts.
    processFor(850);
    map->activitySave(true,true); // Recovery/autosave must not run gameplay QA.
    map->activitySave(false,false); // Failed manual Save must not run QA either.
    processFor(850);
    if (!automaticJobs.open(QIODevice::ReadOnly)) return 1;
    if (!check(automaticJobs.readAll()=="build\n","Cancel/recovery/failed Save started an automatic job")) return 1;
    automaticJobs.close();
    QVariantMap runtimeConfiguration=configuration;
    runtimeConfiguration.insert("runtime",temp.filePath("managed local test"));
    if (!write(script,"import sys,json\nfrom pathlib import Path\nPath(__file__).with_name('runtime-args.json').write_text(json.dumps(sys.argv),encoding='utf8')\nprint(json.dumps({'status':'PASS','managedTestRuntime':True,'runtimeWritten':False,'originalSourceWritten':False,'originalGameWritten':False}))\n")) return 1;
    if (!check(service.start("init-runtime",runtimeConfiguration) && waitForJob(service)
        && service.status().startsWith("Local test runtime ready"),"Managed initialization result rejected")) return 1;
    QFile runtimeArguments(QDir(repo).filePath("tools/runtime-args.json"));
    if (!runtimeArguments.open(QIODevice::ReadOnly)) return 1;
    const auto runtimeValues=QJsonDocument::fromJson(runtimeArguments.readAll()).array();
    runtimeArguments.close();
    if (!check(runtimeValues[1].toString()=="init-runtime" && runtimeValues[2].toString()=="--runtime-root"
        && runtimeValues[3].toString()==temp.filePath("managed local test") && runtimeValues.contains("--protect"),
        "Managed root/protected directories lost in exact argv")) return 1;
    if (!check(service.start("activate-build",runtimeConfiguration) && waitForJob(service),"Managed activation did not finish")) return 1;
    if (!runtimeArguments.open(QIODevice::ReadOnly)) return 1;
    const auto activationValues=QJsonDocument::fromJson(runtimeArguments.readAll()).array();
    runtimeArguments.close();
    if (!check(activationValues[1].toString()=="activate-build" && activationValues.contains(service.lastBuild())
        && activationValues[activationValues.size()-2].toString()=="--map" && activationValues.last().toString()==editable,
        "Activation omitted verified candidate/live map binding")) return 1;
    if (!write(script,"import json\nprint(json.dumps({'status':'PASS','managedTestRuntime':True,'originalSourceWritten':True}))\n")
        || !check(service.start("rollback-runtime",runtimeConfiguration) && waitForJob(service)
            && service.status().startsWith("BLOCKED:"),"Unsafe managed runtime response was accepted")) return 1;
    const QString entry=QDir(runtimeConfiguration.value("runtime").toString()).filePath("game/index.html");
    if (!write(entry,"verified fixture")) return 1;
    if (!write(script,"import sys,json\nfrom pathlib import Path\nr=sys.argv[sys.argv.index('--runtime-root')+1]\nprint(json.dumps({'status':'PASS','managedTestRuntime':True,'originalSourceWritten':False,'originalGameWritten':False,'entry':str(Path(r)/'game/index.html')}))\n")) return 1;
    const QString alias=QFileInfo(entry).absolutePath()+"/./index.html";
    runtimeConfiguration.insert("testEntryAlias",alias);
    service.configureAutomaticBuild(runtimeConfiguration);
    if (!check(service.start("inspect-runtime",runtimeConfiguration) && waitForJob(service)
        && service.testGamePath()==alias,"Verified game alias lost its original browser URL")) return 1;
    runtimeConfiguration.insert("testEntryAlias",editable);
    service.configureAutomaticBuild(runtimeConfiguration);
    if (!check(service.testGamePath().isEmpty(),"Unrelated file accepted as verified game alias")) return 1;
    runtimeConfiguration.remove("testEntryAlias");
    service.configureAutomaticBuild(runtimeConfiguration);
    if (!check(service.testGamePath()==QFileInfo(entry).canonicalFilePath(),"Default verified entry changed without alias")) return 1;
    const QString activationLog=QDir(repo).filePath("tools/activation-jobs.txt");
    if (!write(script,"import sys,json,time\nfrom pathlib import Path\np=Path(__file__).with_name('activation-jobs.txt')\nwith p.open('ab') as f: f.write((sys.argv[1]+'\\n').encode('ascii'))\ntime.sleep(0.2)\nprint(json.dumps({'status':'PASS','runtimeWritten':False,'stagedRuntimeWritten':True,'runtimeReady':True,'managedTestRuntime':True,'originalSourceWritten':False,'originalGameWritten':False,'report':''}))\n")) return 1;
    runtimeConfiguration.insert("autoBuild",true);
    runtimeConfiguration.insert("autoActivate",true);
    service.configureAutomaticBuild(runtimeConfiguration);
    if (!map->saveFile(editable)) return 1;
    if (!check(waitForActivation(service,activationLog,"build-test\nactivate-build\n"),"Automatic activation did not finish exactly once")) return 1;
    QFile activationJobs(activationLog);
    if (!activationJobs.open(QIODevice::ReadOnly)) return 1;
    if (!check(activationJobs.readAll()=="build-test\nactivate-build\n","Verified Save did not activate exactly one local test build")) return 1;
    activationJobs.close();
    service.configureAutomaticBuild(configuration);
    if (!check(service.start("build-test",runtimeConfiguration),"Stale-map test build did not start")) return 1;
    if (!map->addItem(13,10,7,1000)) return 1;
    if (!check(waitForJob(service),"Stale-map test build did not finish")) return 1;
    processFor(150);
    if (!activationJobs.open(QIODevice::ReadOnly)) return 1;
    if (!check(activationJobs.readAll()=="build-test\nactivate-build\nbuild-test\n","Unsaved map activated a stale candidate")) return 1;
    activationJobs.close();
    if (!map->saveFile(editable)) return 1;
    service.configureAutomaticBuild(configuration);
    if (!write(script,"import sys\nfrom pathlib import Path\np=Path(sys.argv[sys.argv.index('--output-directory')+1])/'analysis'/'changes.json'\np.parent.mkdir(parents=True)\np.write_text('{\"status\":\"BLOCKED\"}',encoding='utf8')\nraise SystemExit(2)\n")
        || !check(service.start("build-test",configuration) && waitForJob(service)
            && service.status().startsWith("BLOCKED.") && service.reportPath().endsWith("analysis/changes.json"),
            "Failed Build Test hid the available analysis report")) return 1;
    if (!map->addItem(11,10,7,1000)) return 1;
    if (!check(!service.start("analyze",configuration),"Unsaved map accepted")) return 1;
    QVariantMap protectedBaseline=configuration;
    protectedBaseline.insert("baseline",editable);
    if (!check(!service.saveEditableMap(protectedBaseline) && map->isDirty(),
        "Configured baseline outside Original Source was overwritten")) return 1;
    if (!check(service.saveEditableMap(configuration),"Editable copy save rejected")) return 1;
    if (!map->loadFile(originalMap)) return 1;
    if (!map->addItem(12,10,7,1000)) return 1;
    if (!check(!service.saveEditableMap(configuration) && !map->saveFile(originalMap) && map->isDirty(),
        "Original Source was not protected through service and ordinary Save")) return 1;
    if (!originalInput.open(QIODevice::ReadOnly) || !check(originalInput.readAll()==originalBytes,"Protected source bytes changed")) return 1;
    originalInput.close();
    if (!check(map->saveFile(temp.filePath("saved-as-copy.otbm")),"Save As outside Original Source was rejected")) return 1;
    documents.markCleanShutdown();
    OtbmReader::setProtectedWriteDirectories({});
    return 0;
}
