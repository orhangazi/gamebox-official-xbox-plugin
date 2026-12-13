#include "Packages.h"
#include <QCoreApplication>
#include <QEventLoop>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSharedMemory>
#include <QJsonDocument>
#include <QSet>
#include <QUrlQuery>
#include <cstdio>

namespace {
using Json=QJsonObject;
Json library(const QString &xuid,const QByteArray &auth,const QJsonArray &packages) {
    QNetworkAccessManager network;
    auto request=[&](QUrl url,QByteArray body=QByteArray()) -> Json {
#ifdef GAMEBOX_XBOX_FIXTURE
        return {{"titles",QJsonArray{Json{{"name","Example (PC)"},{"type","Game"},{"titleId","777"},
            {"pfn","Fixture.Game_123456789abcd"},{"detail",Json{{"productId","9TEST1234567"}}}}}}};
#else
        QNetworkRequest req(url);
        req.setTransferTimeout(30000);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
        req.setRawHeader("Authorization",auth);
        req.setRawHeader("x-xbl-contract-version","2");
        req.setRawHeader("Accept-Language","en-US");
        req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
        auto reply=body.isEmpty()?network.get(req):network.post(req,body);
        QEventLoop loop;
        QObject::connect(reply,&QNetworkReply::finished,&loop,&QEventLoop::quit);
        loop.exec();
        reply->deleteLater();
        const int status=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status==404 && !body.isEmpty()) return {{"titles",QJsonArray{}}};
        const auto result=QJsonDocument::fromJson(reply->readAll()).object();
        if (status!=200 || reply->error() || !result["titles"].isArray()) return {{"failure",status}};
        return result;
#endif
    };
    QMap<QString,QString> paths;
    for (const auto &entry:packages) {
        const auto p=entry.toObject();
        paths.insert(p["pfn"].toString(),p["path"].toString());
    }
    QMap<QString,QVariantMap> games;
    QSet<QString> pages;
    QString next;
    do {
        QUrl url("https://titlehub.xboxlive.com/users/xuid("+xuid+")/titles/titlehistory/decoration/detail");
        if (!next.isEmpty()) {
            if (pages.contains(next) || pages.size()>=1000) return {{"failure",-1}};
            pages.insert(next);
            QUrlQuery q; q.addQueryItem("continuationToken",next); url.setQuery(q);
        }
        const auto response=request(url);
        if (response.contains("failure")) return response;
        Xbox::addTitles(response,false,games,paths);
        next=response["pagingInfo"].toObject()["continuationToken"].toString();
        if (next.isEmpty()) next=response["continuationToken"].toString();
    } while (!next.isEmpty());
    const auto families=paths.keys();
    for (qsizetype i=0;i<families.size();i+=20) {
        const Json body{{"pfns",QJsonArray::fromStringList(families.mid(i,20))},{"windowsPhoneProductIds",QJsonArray{}}};
        const auto response=request(QUrl("https://titlehub.xboxlive.com/titles/batch/decoration/detail"),
                                    QJsonDocument(body).toJson(QJsonDocument::Compact));
        if (response.contains("failure")) return response;
        Xbox::addTitles(response,true,games,paths);
    }
    QJsonArray rows;
    for (auto game:games) {
        const auto local=Xbox::match(packages,game["app_id"].toString(),game["external_uid"].toString(),game["xbox_pfn"].toString());
        if (!local.isEmpty()) {
            game["xbox_pfn"]=local["pfn"].toString();
            game["installed_path"]=local["path"].toString();
            if (!Xbox::productId(game["external_uid"].toString()) && local.contains("product")) game["external_uid"]=local["product"].toString();
        }
        rows.append(Json::fromVariantMap(game));
    }
    return {{"account",xuid},{"games",rows}};
}
void send(Json message) {
    message["jsonrpc"]="2.0";
    const auto line=QJsonDocument(message).toJson(QJsonDocument::Compact)+'\n';
    fwrite(line.constData(),1,line.size(),stdout);
    fflush(stdout);
}
}

int main(int argc,char **argv) {
    QCoreApplication app(argc,argv);
    setvbuf(stdin,nullptr,_IONBF,0);
    char line[65536];
    if (!fgets(line,sizeof(line),stdin)) return 1;
    const auto rpc=QJsonDocument::fromJson(line).object();
    const auto id=rpc.value("id");
    const auto method=rpc["method"].toString();
    const auto params=rpc["params"].toObject();
    auto reply=[id](Json result) { send({{"id",id},{"result",result}}); return 0; };
    auto error=[id](int code,QString message) {
        send({{"id",id},{"error",Json{{"code",code},{"message",message}}}});
        return 1;
    };
    if (rpc["jsonrpc"]!="2.0" || !id.isDouble()) return error(-32600,"Invalid request");
    if (method=="initialize") return reply({{"apiVersion",1},{"platform","xbox"}});
    const auto product=params["product"].toString().toUpper();
    if (method=="install" || method=="client") {
        if (!Xbox::productId(product)) return error(-32602,"Missing PC store ID");
        return reply({{"url","msxbox://game/?productId="+product}});
    }
    try {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        if (method=="getInstalledGames") return reply({{"packages",Xbox::packages()}});
        if (method=="launch" || method=="manage") {
            const auto local=Xbox::match(Xbox::packages(),params["gameId"].toString(),product,params["pfn"].toString());
            const auto family=local["pfn"].toString();
            if (family.isEmpty()) return error(-32003,"Installation unavailable");
            if (method=="manage") return reply({{"url","ms-settings:appsfeatures-app?"+family}});
            if (Xbox::launch(family)) return reply({{"launched",true}});
            return error(-32004,"No unique launch entry");
        }
        if (method=="getLibrary") {
            const auto key=params["session"].toString(),account=params["account"].toString();
            if (!QRegularExpression(R"(\Agamebox-xbox-[0-9a-f]{32}\z)").match(key).hasMatch()
                || !QRegularExpression(R"(\A[0-9]{1,20}\z)").match(account).hasMatch()) return error(-32602,"Invalid session");
            QSharedMemory memory(key);
            if (!memory.attach(QSharedMemory::ReadOnly) || memory.size()<65536) return error(-32001,"No session");
            const auto bytes=static_cast<const char*>(memory.constData());
            const QByteArray auth(bytes,strnlen(bytes,65536));
            if (!auth.startsWith("XBL3.0 x=") || auth.contains('\r') || auth.contains('\n')) return error(-32001,"Invalid session");
            QCoreApplication::addLibraryPath(QDir(app.applicationDirPath()+"/../..").absolutePath());
            return reply(library(account,auth,Xbox::packages()));
        }
    } catch (const winrt::hresult_error &) { return error(-32002,"Windows package operation failed"); }
    return error(-32601,"Unknown method");
}
