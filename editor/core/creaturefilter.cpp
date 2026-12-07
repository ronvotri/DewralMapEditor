#include "creaturefilter.h"

#include "creaturestore.h"

CreatureFilter::CreatureFilter(QObject *parent)
    : QSortFilterProxyModel(parent)
{
}

void CreatureFilter::setSearchText(const QString &text)
{
    if (m_searchText == text) return;
    beginFilterChange();
    m_searchText = text;
    endFilterChange(Direction::Rows);
    emit searchTextChanged();
}

void CreatureFilter::setTypeFilter(const QString &type)
{
    const QString normalized = type == QLatin1String("npc")
        || type == QLatin1String("monster")
        || type == QLatin1String("collection") ? type : QStringLiteral("all");
    if (m_typeFilter == normalized) return;
    beginFilterChange();
    m_typeFilter = normalized;
    endFilterChange(Direction::Rows);
    emit typeFilterChanged();
}

void CreatureFilter::setCollectionMonsters(const QStringList &monsters)
{
    if (m_collectionMonsters == monsters) return;
    beginFilterChange();
    m_collectionMonsters = monsters;
    m_collectionMonsterKeys.clear();
    for (const QString &monster : monsters)
        m_collectionMonsterKeys.insert(monster.toCaseFolded());
    endFilterChange(Direction::Rows);
    emit collectionMonstersChanged();
}

int CreatureFilter::rowForCreature(const QString &name, bool isNpc) const
{
    const auto *store = qobject_cast<const CreatureStore *>(sourceModel());
    if (!store) return -1;
    const int sourceRow = store->rowForCreature(name, isNpc);
    if (sourceRow < 0) return -1;
    const QModelIndex proxyIndex = mapFromSource(store->index(sourceRow, 0));
    return proxyIndex.isValid() ? proxyIndex.row() : -1;
}

static QString creatureQuickKey(const QModelIndex &index)
{
    return (index.data(CreatureStore::IsNpcRole).toBool() ? QStringLiteral("n:") : QStringLiteral("m:"))
        + index.data(CreatureStore::NameRole).toString().toCaseFolded();
}

void CreatureFilter::setQuickCreatures(const QStringList &keys)
{
    if (m_quickCreatures == keys) return;
    m_quickCreatures = keys;
    m_quickRanks.clear();
    for (int i=0; i<keys.size(); ++i) {
        const QString key=keys[i].toCaseFolded();
        if ((key.startsWith(QLatin1String("m:")) || key.startsWith(QLatin1String("n:"))) && !m_quickRanks.contains(key))
            m_quickRanks.insert(key,i);
    }
    invalidate();
    emit quickCreaturesChanged();
}

void CreatureFilter::setQuickOnly(bool enabled)
{
    if (m_quickOnly == enabled) return;
    m_quickOnly=enabled;
    invalidate(); sort(enabled ? 0 : -1);
    emit quickOnlyChanged();
}

bool CreatureFilter::lessThan(const QModelIndex &left,const QModelIndex &right) const
{
    if (!m_quickOnly) return QSortFilterProxyModel::lessThan(left,right);
    return m_quickRanks.value(creatureQuickKey(left),m_quickRanks.size())
        < m_quickRanks.value(creatureQuickKey(right),m_quickRanks.size());
}

int CreatureFilter::sourceRow(int proxyRow) const
{
    if (proxyRow < 0 || proxyRow >= rowCount()) return -1;
    const QModelIndex sourceIndex = mapToSource(index(proxyRow, 0));
    return sourceIndex.isValid() ? sourceIndex.row() : -1;
}

bool CreatureFilter::filterAcceptsRow(int sourceRow,
                                      const QModelIndex &sourceParent) const
{
    const QAbstractItemModel *source = sourceModel();
    if (!source) return false;
    const QModelIndex index = source->index(sourceRow, 0, sourceParent);
    const bool isNpc = index.data(CreatureStore::IsNpcRole).toBool();
    if (m_quickOnly && !m_quickRanks.contains(creatureQuickKey(index))) return false;

    if (m_typeFilter == QLatin1String("npc") && !isNpc) return false;
    if (m_typeFilter == QLatin1String("monster") && isNpc) return false;

    if (m_typeFilter != QLatin1String("collection") && m_searchText.isEmpty())
        return true;

    const QString name = index.data(CreatureStore::NameRole).toString();
    if (m_typeFilter == QLatin1String("collection")
        && (isNpc || !m_collectionMonsterKeys.contains(name.toCaseFolded())))
        return false;
    return name.contains(m_searchText, Qt::CaseInsensitive);
}
