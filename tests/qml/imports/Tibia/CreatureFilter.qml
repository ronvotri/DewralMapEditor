import QtQuick

ListModel {
    property var sourceModel
    property string searchText: ""
    property string typeFilter: "all"
    property list<string> collectionMonsters: []
    property list<string> quickCreatures: []
    property bool quickOnly: false
    property bool groupVariants: false
    onQuickCreaturesChanged: refresh()
    onQuickOnlyChanged: refresh()
    onSourceModelChanged: refresh()
    onSearchTextChanged: refresh()
    onTypeFilterChanged: refresh()
    onCollectionMonstersChanged: refresh()

    function refresh() {
        clear();
        for (const creature of sourceModel || []) {
            const quickKey=(creature.isNpc ? "n:" : "m:") + creature.name.toLowerCase();
            if (quickOnly && !quickCreatures.includes(quickKey)) continue;
            if (typeFilter === "npc" && !creature.isNpc
                    || typeFilter === "monster" && creature.isNpc
                    || typeFilter === "collection" && (creature.isNpc || !collectionMonsters.includes(creature.name)))
                continue;
            if (creature.name.toLowerCase().includes(searchText.toLowerCase()))
                append(Object.assign({}, creature, {familyName: creature.name, familyCount: 1, familyExpanded: false}));
        }
    }

    function rowForCreature(name, isNpc) {
        for (let row = 0; row < count; ++row) {
            const creature = get(row);
            if (creature.name === name && creature.isNpc === isNpc)
                return row;
        }
        return -1;
    }
    function toggleFamily(name, isNpc) {}
    function revealCreature(name, isNpc) { return rowForCreature(name, isNpc); }
    function sourceRow(row) {
        if (row < 0 || row >= count) return -1;
        const value = get(row);
        return (sourceModel || []).findIndex(c => c.name === value.name && c.isNpc === value.isNpc);
    }
}
