#ifndef CREATUREFILTER_H
#define CREATUREFILTER_H

#include <QSortFilterProxyModel>
#include <QSet>
#include <QVector>
#include <QHash>
#include <QString>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

class CreatureFilter : public QSortFilterProxyModel
{
    Q_OBJECT
    QML_NAMED_ELEMENT(CreatureFilter)
    Q_PROPERTY(QString searchText READ searchText WRITE setSearchText
               NOTIFY searchTextChanged)
    Q_PROPERTY(QString typeFilter READ typeFilter WRITE setTypeFilter
               NOTIFY typeFilterChanged)
    Q_PROPERTY(QStringList collectionMonsters READ collectionMonsters WRITE setCollectionMonsters
               NOTIFY collectionMonstersChanged)
    Q_PROPERTY(QStringList quickCreatures READ quickCreatures WRITE setQuickCreatures NOTIFY quickCreaturesChanged)
    Q_PROPERTY(bool groupVariants READ groupVariants WRITE setGroupVariants NOTIFY groupVariantsChanged)
    Q_PROPERTY(bool quickOnly READ quickOnly WRITE setQuickOnly NOTIFY quickOnlyChanged)

public:
    explicit CreatureFilter(QObject *parent = nullptr);

    QString searchText() const { return m_searchText; }
    void setSearchText(const QString &text);

    QString typeFilter() const { return m_typeFilter; }
    void setTypeFilter(const QString &type);
    QStringList collectionMonsters() const { return m_collectionMonsters; }
    void setCollectionMonsters(const QStringList &monsters);
    QStringList quickCreatures() const { return m_quickCreatures; }
    void setQuickCreatures(const QStringList &keys);
    bool quickOnly() const { return m_quickOnly; }
    void setQuickOnly(bool enabled);

    enum GroupRoles { FamilyNameRole = Qt::UserRole + 100, FamilyCountRole, FamilyExpandedRole };
    void setSourceModel(QAbstractItemModel *model) override;
    QHash<int, QByteArray> roleNames() const override;
    QVariant data(const QModelIndex &index, int role) const override;
    bool groupVariants() const { return m_groupVariants; }
    void setGroupVariants(bool enabled);
    Q_INVOKABLE void toggleFamily(const QString &name, bool isNpc);
    Q_INVOKABLE int revealCreature(const QString &name, bool isNpc);
    Q_INVOKABLE int rowForCreature(const QString &name, bool isNpc) const;
    Q_INVOKABLE int sourceRow(int proxyRow) const;

signals:
    void searchTextChanged();
    void typeFilterChanged();
    void collectionMonstersChanged();
    void quickCreaturesChanged();
    void quickOnlyChanged();
    void groupVariantsChanged();

protected:
    bool filterAcceptsRow(int sourceRow,
                          const QModelIndex &sourceParent) const override;
    bool lessThan(const QModelIndex &left, const QModelIndex &right) const override;

private:
    struct Family { QString key, name; int firstRow = -1, count = 0, level = 0; };
    void rebuildFamilies();
    bool groupingActive() const;
    QVector<Family> m_families;
    QSet<QString> m_expandedFamilies;
    QVector<QMetaObject::Connection> m_familyConnections;
    bool m_groupVariants = false;
    QString m_searchText;
    QString m_typeFilter = QStringLiteral("all");
    QStringList m_collectionMonsters;
    QSet<QString> m_collectionMonsterKeys;
    QStringList m_quickCreatures;
    QHash<QString,int> m_quickRanks;
    bool m_quickOnly = false;
};

#endif
