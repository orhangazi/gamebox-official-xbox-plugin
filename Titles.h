#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QVariantMap>
#include <QRegularExpression>

namespace Xbox {
inline bool productId(const QString &id) {
    static const QRegularExpression pattern(R"(\A[A-Za-z0-9]{12}\z)");
    return pattern.match(id).hasMatch();
}
inline bool platform(const QString &value) { return value=="xbox-activity" || value=="xbox"; }
inline void addTitles(const QJsonObject &response,bool installed,QMap<QString,QVariantMap> &games,
                      const QMap<QString,QString> &paths) {
    for (const auto &value : response.value("titles").toArray()) {
        const auto title = value.toObject();
        if (title.value("type").toString() != "Game") continue;
        const auto id = title.value("titleId").toVariant().toString();
        QString name = title.value("name").toString().trimmed();
        if (id.isEmpty() || name.isEmpty()) continue;
        // Cosmetic PC suffixes are not part of the IGDB title.
        for (const auto &suffix : {QString(" (PC)"), QString(" (Windows)"), QString(" for Windows 10"), QString(" - Windows 10")})
            if (name.endsWith(suffix)) name.chop(suffix.size());
        auto row = games.value(id);
        row["app_id"] = id; row["name"] = name.trimmed(); row["ownership_verified"] = false;
        const QString product = title.value("detail").toObject().value("productId").toString(
            title.value("productId").toString());
        if (!product.isEmpty()) row["external_uid"] = product;
        const auto pfn=title.value("pfn").toString();
        const auto path=paths.value(pfn);
        if (!pfn.isEmpty() && (!row.contains("xbox_pfn") || !path.isEmpty())) row["xbox_pfn"]=pfn;
        if (!path.isEmpty()) row["installed_path"] = path;
        row[installed ? "installed" : "played"] = true;
        games[id] = row;
    }
}

inline QJsonObject match(const QJsonArray &packages,const QString &title,const QString &product,const QString &family) {
    QJsonObject best;
    int score=0;
    for (const auto &item:packages) {
        const auto p=item.toObject();
        const auto store=p["product"].toString();
        const bool exact=productId(product) && product.compare(store,Qt::CaseInsensitive)==0;
        const bool sameFamily=!family.isEmpty() && family.compare(p["pfn"].toString(),Qt::CaseInsensitive)==0;
        const bool sameTitle=!title.isEmpty() && p["title"]==title;
        if (productId(product) && productId(store) && !exact && !sameFamily) continue;
        const int rank=(exact?4:0)+(sameFamily?2:0)+(sameTitle?1:0);
        if (rank>score) { score=rank; best=p; }
        else if (rank && rank==score) best={};
    }
    return best;
}
}
