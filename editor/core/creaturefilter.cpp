#include "creaturefilter.h"

#include "creaturestore.h"
#include <QRegularExpression>

CreatureFilter::CreatureFilter(QObject *parent)
    : QSortFilterProxyModel(parent)
{
}

static QPair<QString, int> creatureFamily(const QString &name, bool isNpc)
{
    // Only a trailing explicit level/range is presentation metadata. NPC names
    // are never split and exact server definition names remain in NameRole.
    static const QRegularExpression level(QStringLiteral(R"(^(.*?)(?:\s+(\d+)|\s*(\d+)\s*[-–]\s*\d+)\s*$)"));
    if (!isNpc) {
        const auto match = level.match(name);
        if (match.hasMatch() && !match.captured(1).trimmed().isEmpty())
            return {match.captured(1).trimmed(), match.captured(2).isEmpty()
                ? match.captured(3).toInt() : match.captured(2).toInt()};
    }
    return {name, 0};
}

void CreatureFilter::setSourceModel(QAbstractItemModel *model)
{
    for (const auto &connection : m_familyConnections) disconnect(connection);
    m_familyConnections.clear();
    QSortFilterProxyModel::setSourceModel(model);
    if (model) {
        const auto rebuild = [this] { rebuildFamilies(); invalidate(); };
        m_familyConnections.append(connect(model, &QAbstractItemModel::modelReset, this, rebuild));
        m_familyConnections.append(connect(model, &QAbstractItemModel::rowsInserted, this, rebuild));
        m_familyConnections.append(connect(model, &QAbstractItemModel::rowsRemoved, this, rebuild));
        m_familyConnections.append(connect(model, &QAbstractItemModel::dataChanged, this, rebuild));
    }
    rebuildFamilies();
    invalidate();
}

void CreatureFilter::rebuildFamilies()
{
    m_families.clear();
    const auto *source = sourceModel();
    if (!source) return;
    QHash<QString, int> first, counts;
    for (int row = 0; row < source->rowCount(); ++row) {
        const auto index = source->index(row, 0);
        const bool npc = index.data(CreatureStore::IsNpcRole).toBool();
        const auto parsed = creatureFamily(index.data(CreatureStore::NameRole).toString(), npc);
        const QString key = (npc ? QStringLiteral("n:") : QStringLiteral("m:")) + parsed.first.toCaseFolded();
        if (!first.contains(key)) first.insert(key, row);
        ++counts[key];
        m_families.append({key, parsed.first, first.value(key), 0, parsed.second});
    }
    for (auto &family : m_families) family.count = counts.value(family.key);
}

bool CreatureFilter::groupingActive() const
{
    return m_groupVariants && !m_quickOnly && m_searchText.isEmpty()
        && m_typeFilter != QLatin1String("collection");
}

QHash<int, QByteArray> CreatureFilter::roleNames() const
{
    auto roles = QSortFilterProxyModel::roleNames();
    roles[FamilyNameRole] = "familyName";
    roles[FamilyCountRole] = "familyCount";
    roles[FamilyExpandedRole] = "familyExpanded";
    return roles;
}

QVariant CreatureFilter::data(const QModelIndex &index, int role) const
{
    if (role < FamilyNameRole || role > FamilyExpandedRole)
        return QSortFilterProxyModel::data(index, role);
    const int row = mapToSource(index).row();
    if (row < 0 || row >= m_families.size()) return {};
    const auto &family = m_families[row];
    if (role == FamilyNameRole) return family.name;
    if (role == FamilyCountRole) return groupingActive() ? family.count : 1;
    return m_expandedFamilies.contains(family.key);
}

void CreatureFilter::setGroupVariants(bool enabled)
{
    if (m_groupVariants == enabled) return;
    m_groupVariants = enabled;
    invalidate(); sort((enabled || m_quickOnly) ? 0 : -1);
    emit groupVariantsChanged();
}

void CreatureFilter::toggleFamily(const QString &name, bool isNpc)
{
    const auto parsed = creatureFamily(name, isNpc);
    const QString key = (isNpc ? QStringLiteral("n:") : QStringLiteral("m:")) + parsed.first.toCaseFolded();
    if (!m_expandedFamilies.remove(key)) m_expandedFamilies.insert(key);
    invalidate();
}

int CreatureFilter::revealCreature(const QString &name, bool isNpc)
{
    if (groupingActive()) {
        const auto parsed = creatureFamily(name, isNpc);
        m_expandedFamilies.insert((isNpc ? QStringLiteral("n:") : QStringLiteral("m:")) + parsed.first.toCaseFolded());
        invalidate();
    }
    return rowForCreature(name, isNpc);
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
    invalidate(); sort((enabled || m_groupVariants) ? 0 : -1);
    emit quickOnlyChanged();
}

bool CreatureFilter::lessThan(const QModelIndex &left,const QModelIndex &right) const
{
    if (!m_quickOnly) {
        if (groupingActive() && left.row() < m_families.size() && right.row() < m_families.size()) {
            const auto &a = m_families[left.row()]; const auto &b = m_families[right.row()];
            if (a.key != b.key) return a.key < b.key;
            if (a.level != b.level) return a.level < b.level;
        }
        return left.row() < right.row();
    }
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
    if (groupingActive() && sourceRow < m_families.size()) {
        const auto &family = m_families[sourceRow];
        if (sourceRow != family.firstRow && !m_expandedFamilies.contains(family.key)) return false;
    }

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
