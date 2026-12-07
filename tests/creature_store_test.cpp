#include "creaturefilter.h"
#include "creaturestore.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QUuid>

#include <cstdlib>

namespace {
bool writeFile(const QString &path, const QByteArray &contents)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly | QIODevice::Truncate)
        && file.write(contents) == contents.size();
}
}

int main(int argc, char **argv)
{
    QCoreApplication application(argc, argv);
    QTemporaryDir sourceDirectory;
    if (!sourceDirectory.isValid()) return EXIT_FAILURE;

    const QString definitionPath = sourceDirectory.filePath(QStringLiteral("alice.xml"));
    const QString indexPath = sourceDirectory.filePath(QStringLiteral("npcs.xml"));
    const QString monsterPath = sourceDirectory.filePath(QStringLiteral("item-monster.xml"));
    const QString itemNpcPath = sourceDirectory.filePath(QStringLiteral("item-npc.xml"));
    if (!writeFile(definitionPath,
                   QByteArrayLiteral("<npc name=\"Alice\"><look type=\"128\" "
                                     "head=\"10\" body=\"20\" legs=\"30\" "
                                     "feet=\"40\"/></npc>"))
        || !writeFile(indexPath,
                      QByteArrayLiteral("<npcs><npc name=\"Alice\" "
                                        "file=\"alice.xml\"/></npcs>"))
        || !writeFile(monsterPath,
                      QByteArrayLiteral("<monster name=\"Item Monster\">"
                                        "<look typeex=\"5710\" corpse=\"8311\"/>"
                                        "</monster>"))
        || !writeFile(itemNpcPath,
                      QByteArrayLiteral("<npc name=\"Item NPC\">"
                                        "<look lookitem=\"5710\"/></npc>"))) {
        return EXIT_FAILURE;
    }

    const QString profile = QStringLiteral("creature-store-test-%1")
                                .arg(QUuid::createUuid().toString(QUuid::Id128));
    const QString profileDirectory = QDir(QCoreApplication::applicationDirPath())
                                         .filePath(QStringLiteral("data/%1").arg(profile));
    CreatureStore store;
    store.loadForDir(profile);
    const QVariantMap result = store.importOtFile(indexPath);
    const CreatureStore::CreatureType *npc = store.byNameAndType(
        QStringLiteral("Alice"), true);
    bool passed = result.value(QStringLiteral("success")).toBool()
        && result.value(QStringLiteral("imported")).toInt() == 1
        && npc && npc->lookType == 128 && store.rowForCreature(
            QStringLiteral("Alice"), true) == 0;

    const QVariantMap itemResult = store.importOtFiles({monsterPath, itemNpcPath});
    const CreatureStore::CreatureType *monster = store.byNameAndType(
        QStringLiteral("Item Monster"), false);
    const CreatureStore::CreatureType *itemNpc = store.byNameAndType(
        QStringLiteral("Item NPC"), true);
    passed = passed && itemResult.value(QStringLiteral("success")).toBool()
        && itemResult.value(QStringLiteral("imported")).toInt() == 2
        && monster && monster->lookType == 0 && monster->lookItem == 5710
        && itemNpc && itemNpc->lookType == 0 && itemNpc->lookItem == 5710;

    // Import, editing and persistence must retain the server ID, not the corpse
    // ID or a client ID tied to the currently loaded assets.
    passed = passed && store.saveCreature(
        QStringLiteral("Item Monster"), QStringLiteral("Item Monster"), false,
        0, 5710, 0, 0, 0, 0);
    CreatureStore reloaded;
    passed = passed && reloaded.loadForDir(profile);
    monster = reloaded.byNameAndType(QStringLiteral("Item Monster"), false);
    itemNpc = reloaded.byNameAndType(QStringLiteral("Item NPC"), true);
    passed = passed && monster && monster->lookType == 0 && monster->lookItem == 5710
        && itemNpc && itemNpc->lookItem == 5710 && reloaded.count() == 3;

    CreatureFilter filter;
    filter.setSourceModel(&reloaded);
    filter.setTypeFilter(QStringLiteral("collection"));
    filter.setCollectionMonsters({QStringLiteral("item monster"), QStringLiteral("Item NPC")});
    passed = passed && filter.rowCount() == 1
        && filter.rowForCreature(QStringLiteral("Item Monster"), false) == 0
        && filter.rowForCreature(QStringLiteral("Item NPC"), true) == -1;
    filter.setSearchText(QStringLiteral("Alice"));
    passed = passed && filter.rowCount() == 0;
    filter.setSearchText({});
    filter.setCollectionMonsters({});
    passed = passed && filter.rowCount() == 0;
    filter.setTypeFilter(QStringLiteral("monster"));
    passed = passed && filter.rowCount() == 1;

    filter.setTypeFilter(QStringLiteral("all"));
    filter.setQuickCreatures({QStringLiteral("n:item npc"),QStringLiteral("m:item monster")});
    filter.setQuickOnly(true);
    passed = passed && filter.rowCount()==2
        && filter.index(0,0).data(CreatureStore::NameRole).toString()==QStringLiteral("Item NPC")
        && filter.sourceRow(0)==reloaded.rowForCreature(QStringLiteral("Item NPC"),true);
    filter.setQuickCreatures({QStringLiteral("m:ITEM MONSTER"),QStringLiteral("n:Item NPC")});
    passed = passed && filter.index(0,0).data(CreatureStore::NameRole).toString()==QStringLiteral("Item Monster");
    filter.setSearchText(QStringLiteral("monster"));
    passed = passed && filter.rowCount()==1;
    filter.setTypeFilter(QStringLiteral("npc"));
    passed = passed && filter.rowCount()==0;
    filter.setSearchText({});
    passed = passed && filter.rowCount()==1;
    filter.setQuickCreatures({});
    passed = passed && filter.rowCount()==0;
    filter.setQuickOnly(false);filter.setTypeFilter(QStringLiteral("monster"));
    passed = passed && filter.rowCount()==1;

    // Grouping is presentation-only: exact names, NPC separation, reveal and
    // filtered/favorite variants remain addressable after source resets.
    for (const QString &name : {QStringLiteral("Abra"), QStringLiteral("Abra40-50"), QStringLiteral("Abra 60Ã¢â‚¬â€œ65")})
        passed = passed && reloaded.saveCreature({}, name, false, 1, 0, 0, 0, 0, 0);
    const QString familyNpc = sourceDirectory.filePath(QStringLiteral("family-npc.xml"));
    passed = passed && writeFile(familyNpc,QByteArrayLiteral("<npc name=\"Abra\"><look type=\"2\"/></npc>"))
        && reloaded.importOtFile(familyNpc).value(QStringLiteral("success")).toBool();
    filter.setTypeFilter(QStringLiteral("all")); filter.setGroupVariants(true);
    if (!passed || filter.rowCount() != 5) {
        qCritical() << "Collapsed family count" << filter.rowCount() << "store" << reloaded.count() << reloaded.errorString();
        return EXIT_FAILURE;
    }
    const int collapsed = filter.rowForCreature(QStringLiteral("Abra"), false);
    passed = passed && collapsed >= 0 && filter.index(collapsed,0).data(CreatureFilter::FamilyCountRole).toInt() == 3
        && filter.rowForCreature(QStringLiteral("Abra40-50"), false) == -1;
    filter.toggleFamily(QStringLiteral("Abra"), false);
    passed = passed && filter.rowCount() == 7 && filter.rowForCreature(QStringLiteral("Abra40-50"), false) >= 0;
    filter.toggleFamily(QStringLiteral("Abra40-50"), false);
    passed = passed && filter.rowCount() == 5
        && filter.revealCreature(QStringLiteral("Abra 60Ã¢â‚¬â€œ65"), false) >= 0;
    filter.toggleFamily(QStringLiteral("Abra"), false);
    filter.setSearchText(QStringLiteral("Abra"));
    passed = passed && filter.rowCount() == 4;
    filter.setSearchText({}); filter.setQuickCreatures({QStringLiteral("m:abra40-50")}); filter.setQuickOnly(true);
    passed = passed && filter.rowCount() == 1
        && filter.index(0,0).data(CreatureStore::NameRole).toString() == QStringLiteral("Abra40-50");
    filter.setQuickOnly(false); filter.setGroupVariants(false); filter.setTypeFilter(QStringLiteral("monster"));
    reloaded.setUsageProbe([](const QString &,bool) { return 2; });
    const auto *templatePointer = reloaded.byNameAndType(QStringLiteral("Item Monster"),false);
    if (!templatePointer) return EXIT_FAILURE;
    const auto templateCreature = *templatePointer;
    passed = passed && reloaded.saveCreature({},QStringLiteral("Item Monster 60-65"),false,
        templateCreature.lookType,templateCreature.lookItem,1,2,3,4)
        && !reloaded.saveCreature({},QStringLiteral("Item Monster 60-65"),false,0,5710,0,0,0,0)
        && reloaded.byNameAndType(QStringLiteral("Item Monster"),false)->lookItem==5710;
    CreatureStore variantReloaded;
    passed = passed && variantReloaded.loadForDir(profile)
        && variantReloaded.byNameAndType(QStringLiteral("Item Monster 60-65"),false)
        && variantReloaded.byNameAndType(QStringLiteral("Item Monster 60-65"),false)->lookItem==5710;
    passed = passed && !reloaded.removeCreature(QStringLiteral("Item Monster"))
        && reloaded.errorString().contains(QStringLiteral("used by 2"))
        && !reloaded.saveCreature(QStringLiteral("Item Monster"),QStringLiteral("Renamed"),false,0,5710,0,0,0,0)
        && reloaded.saveCreature(QStringLiteral("Item Monster"),QStringLiteral("Item Monster"),false,0,5710,1,2,3,4);
    reloaded.setUsageProbe([](const QString &,bool) { return -1; });
    passed = passed && !reloaded.removeCreature(QStringLiteral("Item Monster"));
    reloaded.setUsageProbe([](const QString &,bool) { return 0; });
    passed = passed && reloaded.removeCreature(QStringLiteral("Item Monster"));

    QDir(profileDirectory).removeRecursively();
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
