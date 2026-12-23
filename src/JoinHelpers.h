#ifndef LAZYORM_JOIN_HELPERS_H
#define LAZYORM_JOIN_HELPERS_H

#include "JoinAbstract.h"
#include "SqlComposition.h"
#include <functional>

namespace LazyOrm::JoinHelpers {

inline char identifierQuote(SqlComposition::Dialect dialect)
{
    return dialect == SqlComposition::Dialect::PostgreSQL ? '"' : '`';
}

inline std::string propertiesToJoinedString(
    const LazyOrm &lazyOrm,
    SqlComposition::Dialect dialect,
    const std::function<std::string(const std::string &, const std::vector<std::string> &)> &joinStrings)
{
    const char quoteChar = identifierQuote(dialect);
    const auto table = SqlComposition::dialectIdentifier(lazyOrm.tableName(), quoteChar);
    if (table.empty() || DbVariant(lazyOrm.tableName()).trim().empty()) return {};
    const auto tableName = table + ".";
    std::vector<std::string> keys;
    for (const auto &[key, value] : lazyOrm.properties()) {
        (void)value;
        const auto text = key.toString();
        if (key.trim().empty() || SqlComposition::containsNullByte(text)) return {};
        if (text.starts_with("[func]") || text.starts_with("[no']") || text.starts_with("[no`]")) {
            if (DbVariant(key.toCleanString()).trim().empty()) return {};
            bool ok = true;
            const auto quoted = SqlComposition::quoteIdentifier(key, dialect, false, true, false, &ok);
            if (!ok || quoted.empty()) return {};
            keys.push_back(quoted);
        } else if (DbVariant(text).toLowerString().find(" as ") != std::string::npos ||
                   text.find(" -> ") != std::string::npos) {
            bool ok = true;
            const auto quoted = SqlComposition::quoteIdentifier(key, dialect, true, false, false, &ok);
            if (!ok || quoted.empty()) return {};
            keys.push_back(tableName + quoted);
        } else if (!text.empty()) {
            const auto identifier = SqlComposition::dialectIdentifier(text, quoteChar, true);
            if (identifier.empty()) {
                return {};
            }
            keys.push_back(text.find('.') == std::string::npos ? tableName + identifier : identifier);
        }
    }
    return joinStrings(", \n", keys);
}

inline std::string makeCondition(const LazyOrm &primaryOne, const Joined &j, SqlComposition::Dialect dialect)
{
    const char quoteChar = identifierQuote(dialect);
    const auto primaryTable = SqlComposition::dialectIdentifier(primaryOne.tableName(), quoteChar);
    const auto joinedTable = SqlComposition::dialectIdentifier(j.joinedOne.tableName(), quoteChar);
    if (primaryTable.empty() || DbVariant(primaryOne.tableName()).trim().empty() ||
        SqlComposition::dialectIdentifier(j.primaryColumn, quoteChar).empty() ||
        SqlComposition::dialectIdentifier(j.joinedColumn, quoteChar).empty() ||
        j.primaryColumn == "*" || j.joinedColumn == "*") {
        return {};
    }
    const auto qualify = [quoteChar](const std::string &table, const std::string &column) {
        return column.find('.') == std::string::npos
                   ? table + "." + SqlComposition::dialectIdentifier(column, quoteChar)
                   : SqlComposition::dialectIdentifier(column, quoteChar);
    };
    return joinedTable + " ON " + qualify(primaryTable, j.primaryColumn) + " = " +
           qualify(joinedTable, j.joinedColumn);
}

inline std::string joinedToString(const LazyOrm &primaryOne, const Joined &joined,
                                  SqlComposition::Dialect dialect, bool allowFullJoin)
{
    const char quoteChar = identifierQuote(dialect);
    const auto table = SqlComposition::dialectIdentifier(joined.joinedOne.tableName(), quoteChar);
    if (table.empty() || DbVariant(joined.joinedOne.tableName()).trim().empty()) {
        return {};
    }
    if (joined.joinRole != CrossJoin &&
        (DbVariant(joined.primaryColumn).trim().empty() || DbVariant(joined.joinedColumn).trim().empty())) {
        return {};
    }
    const auto condition = joined.joinRole == CrossJoin ? "" : makeCondition(primaryOne, joined, dialect);
    if (joined.joinRole != CrossJoin && condition.empty()) {
        return {};
    }
    switch (joined.joinRole) {
    case LeftJoin:
        return "LEFT JOIN " + condition;
    case RightJoin:
        return "RIGHT JOIN " + condition;
    case InnerJoin:
        return "INNER JOIN " + condition;
    case FullJoin:
        return allowFullJoin ? ("FULL JOIN " + condition) : std::string{};
    case CrossJoin:
        return "CROSS JOIN " + table;
    }
    return {};
}

// Filter is the concrete class: its clause renderers are public there only.
template <class Filter>
inline std::string assembleQuery(std::string baseQuery,
                                 const std::string &whereSql,
                                 bool hasWhere,
                                 const std::string &havingSql,
                                 bool hasHaving,
                                 const Filter &filter)
{
    if (baseQuery.empty() || !SqlComposition::limit(filter.limitConditions()).valid ||
        (hasWhere && whereSql.empty()) ||
        (hasHaving && havingSql.empty())) {
        return {};
    }

    baseQuery.append(whereSql);
    SqlComposition::append(baseQuery, filter.groupString());
    SqlComposition::append(baseQuery, havingSql);
    SqlComposition::append(baseQuery, filter.orderbyString());
    SqlComposition::append(baseQuery, filter.limitString());
    baseQuery.append(";");
    return baseQuery;
}

} // namespace LazyOrm::JoinHelpers

#endif // LAZYORM_JOIN_HELPERS_H
