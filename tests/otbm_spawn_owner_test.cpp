#include "otbmreader.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QFile>
#include <QDir>
#include <cstdio>

static bool check(bool ok, const char *message) {
    if (!ok) std::fprintf(stderr,"%s\n",message);
    return ok;
}
static quint64 owner(int x,int y,int z) { return ((quint64(z)<<48)|(quint64(y)<<24)|quint64(x))+1; }
int main(int argc,char **argv) {
    QCoreApplication app(argc,argv);
    QTemporaryDir dir;
    if (!check(dir.isValid(),"Temporary directory")) return 1;
    const QString file=dir.filePath("map.otbm");
    OtbmReader seed;
    if (!seed.newMap(1024,1024,860,2,22)
        || !seed.placeItem(100,100,7,1000,0,false,true)
        || !seed.setSpawnAt(100,100,7,4)
        || !seed.setSpawnAt(102,100,7,4)
        || !seed.setCreatureAt(101,100,7,QStringLiteral("Rat"),60,false)
        || !seed.saveFile(file)) return 1;
    QFile xml(dir.filePath(seed.spawnFile()));
    if (!xml.open(QIODevice::WriteOnly)) return 1;
    xml.write("<spawns><spawn centerx=\"100\" centery=\"100\" centerz=\"7\" radius=\"4\"/><spawn centerx=\"102\" centery=\"100\" centerz=\"7\" radius=\"4\"><monster name=\"Rat\" x=\"-1\" y=\"0\" z=\"7\" spawntime=\"60\"/></spawn></spawns>");
    xml.close();
    OtbmReader map;
    if (!check(map.loadFile(file),"Load overlapping groups")
        || !check(map.creatureSpawnOwnerAt(101,100,7)==owner(102,100,7),"Original XML parent")) return 1;
    if (!map.placeItem(105,100,7,1000,0,false,true)
        || !map.setCreatureAt(105,100,7,QStringLiteral("Outer Rat"),60,false)
        || !map.setCreatureSpawnOwnerAt(105,100,7,owner(102,100,7))) return 1;
    const int historyBeforeResize=map.undoCount();
    if (!check(!map.setSpawnAt(102,100,7,2) && map.tileAt(102,100,7)->spawn_radius==4
        && map.creatureSpawnOwnerAt(105,100,7)==owner(102,100,7)
        && map.undoCount()==historyBeforeResize,"Shrinking spawn orphaned a recorded member or mutated history")) return 1;
    if (!map.setSpawnAt(102,100,7,3) || !map.undo()
        || !check(map.tileAt(102,100,7)->spawn_radius==4,"Valid spawn resize was not undoable")) return 1;
    // Keep the original save/reload checks independent from the resize fixture.
    if (!map.clearCreatureAt(105,100,7)) return 1;
    map.setUndoLimit(500);
    if (!map.setCreatureAt(101,100,7,QStringLiteral("Rat"),120,false)
        || !map.saveFile(file)) return 1;
    OtbmReader reloaded;
    if (!check(reloaded.loadFile(file),"Reload edited groups")
        || !check(reloaded.creatureSpawnOwnerAt(101,100,7)==owner(102,100,7),"Save reassigned an overlapping group")
        || !check(reloaded.tileAt(101,100,7)->creature_spawntime==120,"Respawn lost on save")) return 1;
    if (!map.clearCreatureAt(101,100,7)
        || !check(map.creatureSpawnOwnerAt(101,100,7)==0,"Deleted creature retained parent")
        || !map.undo()
        || !check(map.creatureSpawnOwnerAt(101,100,7)==owner(102,100,7),"Undo lost parent")) return 1;
    if (!map.redo() || !check(map.creatureSpawnOwnerAt(101,100,7)==0,"Redo lost ownership deletion")) return 1;
    const auto prior = reloaded.studioNpcs();
    const auto sample = QStringLiteral(R"({"schema":1,"npcs":[{"name":"Iris","text":"Chào bạn!"}]})");
    if (!reloaded.stageStudioNpcs(sample,prior).isEmpty() || !reloaded.isDirty()
        || reloaded.stageStudioNpcs(prior,prior).isEmpty() || !reloaded.saveFile(file)) return 1;
    OtbmReader again;
    if (!again.loadFile(file) || again.studioNpcs()!=sample
        || again.creatureSpawnOwnerAt(101,100,7)!=owner(102,100,7)) return 1;
    if (!again.stageStudioNpcs(prior,sample).isEmpty() || !again.saveFile(file)) return 1;
    QFile backup(file+QStringLiteral(".npcs.json.bak"));
    if (!backup.open(QIODevice::ReadOnly) || backup.readAll()!=sample.toUtf8()) return 1;
    return 0;
}
