#pragma once
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Management.Deployment.h>
#include <winrt/Windows.ApplicationModel.Core.h>
#include <winrt/Windows.Storage.h>
#include "Titles.h"
#include <QFile>
#include <QDir>
#include <QXmlStreamReader>

namespace Xbox {
inline QString text(const winrt::hstring &value) {
    return QString::fromWCharArray(value.c_str(),int(value.size()));
}
inline void readIdentity(const QString &path,QJsonObject &record) {
    QFile file(QDir(path).filePath("MicrosoftGame.config"));
    if (!file.open(QIODevice::ReadOnly)) return;
    QXmlStreamReader xml(file.read(1024*1024));
    QString product,title;
    while (!xml.atEnd()) {
        xml.readNext();
        if (!xml.isStartElement()) continue;
        if (xml.name()==u"StoreId") product=xml.readElementText().trimmed();
        else if (xml.name()==u"TitleId") {
            bool ok=false;
            const auto id=xml.readElementText().trimmed().toUInt(&ok,16);
            if (ok && id) title=QString::number(id);
        }
    }
    if (xml.hasError()) return;
    if (productId(product)) record["product"]=product;
    if (!title.isEmpty()) record["title"]=title;
}
inline QJsonArray packages() {
#ifdef GAMEBOX_XBOX_FIXTURE
    return {QJsonObject{{"pfn","Fixture.Game_123456789abcd"},{"title","777"},{"product","9TEST1234567"},{"path","C:/Fixture/Game"}}};
#else
    winrt::Windows::Management::Deployment::PackageManager manager;
    QJsonArray result;
    for (const auto &pkg:manager.FindPackagesForUser(L"")) {
        try {
            if (pkg.IsFramework() || pkg.IsResourcePackage() || pkg.IsBundle() || !pkg.Status().VerifyIsOK()) continue;
            const auto path=text(pkg.InstalledLocation().Path());
            if (path.isEmpty()) continue;
            QJsonObject item{{"path",path},{"pfn",text(pkg.Id().FamilyName())}};
            readIdentity(path,item);
            result.append(item);
        } catch (const winrt::hresult_error &) { /* A package may disappear during enumeration. */ }
    }
    return result;
#endif
}
inline bool launch(const QString &pfn) {
#ifdef GAMEBOX_XBOX_FIXTURE
    return pfn=="Fixture.Game_123456789abcd";
#else
    winrt::Windows::Management::Deployment::PackageManager manager;
    for (const auto &pkg:manager.FindPackagesForUser(L"",winrt::hstring(pfn.toStdWString()))) {
        if (!pkg.Status().VerifyIsOK() || text(pkg.Id().FamilyName())!=pfn) continue;
        const auto entries=pkg.GetAppListEntriesAsync().get();
        if (entries.Size()==1) return entries.GetAt(0).LaunchAsync().get();
    }
    return false;
#endif
}
}
