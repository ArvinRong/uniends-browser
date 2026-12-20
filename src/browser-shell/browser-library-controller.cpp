#include "browser-library-controller.h"
#include "browser-library-panel.h"
#include "browser-home-thumbnail.h"
#include "browser-bookmark-tags.h"
#include <QtCore/QSettings>
#include <bb/cascades/Container>
#include <bb/system/SystemDialog>
#include <bb/system/SystemToast>
#include <bb/system/SystemUiButton>
#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QUrl>
#include <QtCore/QVector>
#include <stdio.h>

using namespace bb::system;

/* History and bookmark lists show at most this many newest entries. */
static const unsigned kListLimit=500;

BB10LibraryWorker::BB10LibraryWorker():m_store(0) {}
BB10LibraryWorker::~BB10LibraryWorker(){if(m_store)bb10_store_close(m_store);}

void BB10LibraryWorker::open(const QString& path)
{
    if(m_store){emit opened(true);return;}
    QDir().mkpath(QFileInfo(path).absolutePath());
    m_thumbnails=QFileInfo(path).dir().filePath(QLatin1String("home-thumbnails.ini"));
    BB10StoreResult result=bb10_store_open(path.toUtf8().constData(),&m_store);
    if(result!=BB10_STORE_OK){m_store=0;printf("LIBRARY store open failed result=%d\n",(int)result);}
    emit opened(m_store!=0);
    if(m_store)recent();
}
void BB10LibraryWorker::visit(const QString& url,const QString& title,qint64 timestampMs)
{
    if(!m_store)return;
    BB10StoreResult result=bb10_store_visit(m_store,url.toUtf8().constData(),title.toUtf8().constData(),timestampMs,0);
    if(result==BB10_STORE_OK)recent();
    else printf("LIBRARY visit not recorded result=%d\n",(int)result);
}
void BB10LibraryWorker::bookmarkPut(const QString& url,const QString& title,qint64 timestampMs)
{emit changed(1,m_store && bb10_store_bookmark_put(m_store,url.toUtf8().constData(),title.toUtf8().constData(),timestampMs)==BB10_STORE_OK);}
static int collectRecord(void* output,const BB10StoreItem* item,const char* title)
{
    QVariantMap record;
    record["id"]=qint64(item->id);record["url"]=QString::fromUtf8(item->url);
    record["title"]=QString::fromUtf8(title);record["time"]=qint64(item->timestamp_ms);
    static_cast<QVariantList*>(output)->append(record);return 1;
}
void BB10LibraryWorker::removeRecords(bool bookmarks,const QVariantList& records)
{
    QVector<QByteArray> addresses(records.size());
    QVector<BB10StoreItem> items(records.size());
    for(int i=0;i<records.size();++i){
        const QVariantMap record=records.at(i).toMap();
        addresses[i]=record.value("url").toString().toUtf8();
        items[i].url=addresses[i].constData();
        items[i].id=record.value("id").toLongLong();
        items[i].timestamp_ms=record.value("time").toLongLong();
    }
    QVector<unsigned char> removed(records.size());
    bool ok=bb10_store_remove_reporting(m_store,bookmarks,items.constData(),items.size(),removed.data())==BB10_STORE_OK;
    if(ok && bookmarks){QSettings prefs(bookmarkPreferences(),QSettings::IniFormat);
        for(int i=0;i<records.size();++i)if(removed.at(i))prefs.remove(bookmarkTagKey(records.at(i).toMap().value("url").toString()));}
    if(ok && !bookmarks){
        QVariantList undo;
        for(int i=0;i<records.size();++i)if(removed.at(i)){QVariantMap item=records.at(i).toMap();item.remove("thumbnail");undo.append(item);}
        if(!undo.isEmpty())emit removedHistory(undo);
        recent();
    }
    emit changed(bookmarks?2:3,ok);
}
void BB10LibraryWorker::restoreHistory(QVariantList records)
{
    QVector<QByteArray> urls(records.size()),titles(records.size());QVector<BB10RestoreVisit> visits(records.size());
    for(int i=0;i<records.size();++i){
        const QVariantMap row=records.at(i).toMap();
        urls[i]=row.value("url").toString().toUtf8();titles[i]=row.value("title").toString().toUtf8();
        visits[i].url=urls[i].constData();visits[i].title=titles[i].constData();visits[i].timestamp_ms=row.value("time").toLongLong();
    }
    bool ok=bb10_store_restore_visits(m_store,visits.constData(),visits.size())==BB10_STORE_OK;
    if(ok)recent();
    emit changed(4,ok);
}
void BB10LibraryWorker::load(quint64 ticket,int kind)
{
    QVariantList records;
    bool ok=bb10_store_list_records(m_store,kind==BB10_LIBRARY_BOOKMARKS,kListLimit,collectRecord,&records)==BB10_STORE_OK;
    QSettings cache(m_thumbnails,QSettings::IniFormat);
    QSettings prefs(bookmarkPreferences(),QSettings::IniFormat);
    for(int i=0;i<records.size();++i){
        QVariantMap item=records.at(i).toMap();
        if(kind==BB10_LIBRARY_BOOKMARKS)item["tag"]=prefs.value(bookmarkTagKey(item.value("url").toString()));
        const QString key=QString::fromLatin1(homeThumbnailKey(QUrl(item.value("url").toString())));
        const QByteArray image=cache.value(key).toByteArray();
        if(!image.isEmpty() && image.size()<=128*1024)item["thumbnail"]=image;
        records[i]=item;
    }
    emit loaded(ticket,kind,ok,records);
}
void BB10LibraryWorker::recent()
{
    QVariantList records;
    if(bb10_store_list_records(m_store,false,9,collectRecord,&records)!=BB10_STORE_OK)return;
    QSettings cache(m_thumbnails,QSettings::IniFormat);
    m_homeKeys.clear();
    for(int i=0;i<records.size();++i){
        QVariantMap record=records.at(i).toMap();
        const QString key=QString::fromLatin1(homeThumbnailKey(QUrl(record.value("url").toString())));
        m_homeKeys.insert(key);
        const QByteArray thumbnail=cache.value(key).toByteArray();
        if(thumbnail.size()<=128*1024)record["thumbnail"]=thumbnail;
        records[i]=record;
    }
    foreach(const QString& key,cache.allKeys())
        if(key.startsWith(QLatin1String("document/")) && !m_homeKeys.contains(key))cache.remove(key);
    emit recentLoaded(records);
}
void BB10LibraryWorker::writeThumbnail(QUrl url,QByteArray thumbnail)
{
    const QString key=QString::fromLatin1(homeThumbnailKey(url));
    if(!m_homeKeys.contains(key) || thumbnail.isEmpty() || thumbnail.size()>128*1024)return;
    QSettings cache(m_thumbnails,QSettings::IniFormat);
    cache.setValue(key,thumbnail);
}

BB10LibraryController::BB10LibraryController(const QString& databasePath,QObject* parent)
    :QObject(parent),m_worker(new BB10LibraryWorker()),m_ticket(0),m_kind(0),m_panel(0),m_confirm(0),
     m_ready(false),m_visible(false),m_removeBookmarks(false)
{
    m_panel=new BB10LibraryPanel(1,this);
    m_worker->moveToThread(&m_thread);
    bool ok=connect(&m_thread,SIGNAL(finished()),m_worker,SLOT(deleteLater()));
    ok &=connect(this,SIGNAL(requestOpen(QString)),m_worker,SLOT(open(QString)));
    ok &=connect(this,SIGNAL(requestVisit(QString,QString,qint64)),m_worker,SLOT(visit(QString,QString,qint64)));
    ok &=connect(this,SIGNAL(requestBookmarkPut(QString,QString,qint64)),m_worker,SLOT(bookmarkPut(QString,QString,qint64)));
    ok &=connect(this,SIGNAL(requestDelete(bool,QVariantList)),m_worker,SLOT(removeRecords(bool,QVariantList)));
    ok &=connect(this,SIGNAL(saveThumbnail(QUrl,QByteArray)),m_worker,SLOT(writeThumbnail(QUrl,QByteArray)));
    ok &=connect(this,SIGNAL(requestRestore(QVariantList)),m_worker,SLOT(restoreHistory(QVariantList)));
    ok &=connect(m_worker,SIGNAL(removedHistory(QVariantList)),this,SLOT(historyRemoved(QVariantList)));
    ok &=connect(this,SIGNAL(requestLoad(quint64,int)),m_worker,SLOT(load(quint64,int)));
    ok &=connect(m_worker,SIGNAL(opened(bool)),this,SLOT(workerOpened(bool)));
    ok &=connect(m_worker,SIGNAL(loaded(quint64,int,bool,QVariantList)),this,SLOT(workerLoaded(quint64,int,bool,QVariantList)));
    ok &=connect(m_worker,SIGNAL(recentLoaded(QVariantList)),this,SIGNAL(recentChanged(QVariantList)));
    ok &=connect(m_worker,SIGNAL(changed(int,bool)),this,SLOT(workerChanged(int,bool)));
    ok &=connect(m_panel,SIGNAL(openRequested(quint64,quint64,quint64,int)),this,SLOT(openRow(quint64,quint64,quint64,int)));
    ok &=connect(m_panel,SIGNAL(closeRequested(quint64,quint64,quint64)),this,SLOT(leavePanel()));
    ok &=connect(m_panel,SIGNAL(deleteRecordsRequested(QVariantList)),this,SLOT(removeListRecords(QVariantList)));
    if(!ok || !m_panel->isValid()){puts("FAIL library controller setup");return;}
    m_thread.start();
    emit requestOpen(databasePath);
}

BB10LibraryController::~BB10LibraryController()
{
    /* Stops the worker after its queued work; it closes the store when it is
     * deleted on its own thread. A snapshot still in flight is not delivered. */
    m_thread.quit();m_thread.wait(3000);
    if(m_confirm){m_confirm->disconnect(this);m_confirm->cancel();}

}

bool BB10LibraryController::isValid() const {return m_thread.isRunning() && m_panel && m_panel->isValid();}
bb::cascades::Container* BB10LibraryController::root() const {return m_panel ? m_panel->root() : 0;}

bool BB10LibraryController::storable(const QString& address)
{
    QUrl url(address,QUrl::StrictMode);
    QString scheme=url.scheme().toLower();
    return url.isValid() && (scheme==QLatin1String("http") || scheme==QLatin1String("https")) && !url.host().isEmpty() && url.userInfo().isEmpty() && address.size()<=8000;
}

void BB10LibraryController::workerOpened(bool ok){if(m_ready!=ok){m_ready=ok;emit readyChanged(ok);}}

void BB10LibraryController::recordVisit(const QString& url,const QString& title)
{if(m_ready && storable(url))emit requestVisit(url,title.left(1000),QDateTime::currentMSecsSinceEpoch());}

void BB10LibraryController::addBookmark(const QString& url,const QString& title)
{
    if(!m_ready || !storable(url)){SystemToast* toast=new SystemToast(this);toast->setBody(tr("This page can't be bookmarked"));connect(toast,SIGNAL(finished(bb::system::SystemUiResult::Type)),toast,SLOT(deleteLater()));toast->show();return;}
    emit requestBookmarkPut(url,title.simplified().left(1000),QDateTime::currentMSecsSinceEpoch());
}

void BB10LibraryController::setVisible(bool visible){if(m_visible!=visible){m_visible=visible;emit visibleChanged(visible);}}
void BB10LibraryController::showBookmarks(){show(BB10_LIBRARY_BOOKMARKS);}
void BB10LibraryController::showHistory(){show(BB10_LIBRARY_HISTORY);}

void BB10LibraryController::show(BB10LibraryKind kind)
{
    if(!isValid() || !m_ready)return;
    if(m_confirm)hide();
    m_kind=kind;
    if(!m_panel->showLoading(++m_ticket,1,kind==BB10_LIBRARY_BOOKMARKS?BB10LibraryPanel::Bookmarks:BB10LibraryPanel::History))return;
    m_records.clear();setVisible(true);emit requestLoad(m_ticket,kind);
}
void BB10LibraryController::workerLoaded(quint64 ticket,int kind,bool ok,QVariantList records)
{
    if(ticket!=m_ticket || !m_visible || kind!=m_kind)return;
    if(!ok){m_panel->showError(ticket,2,QString());return;}
    m_records=records;m_panel->showRecords(ticket,2,records);
}
void BB10LibraryController::openRow(quint64,quint64 ticket,quint64 revision,int row)
{
    if(!m_visible || ticket!=m_ticket || revision!=2 || row<0 || row>=m_records.size())return;
    const QString url=m_records.at(row).toMap().value("url").toString();hide();emit openRequested(url);
}
void BB10LibraryController::startSelection()
{if(m_visible)m_panel->startSelection();}
void BB10LibraryController::removeHomeRecords(const QVariantList& records)
{if(!m_visible)confirmRemoval(false,records);}
void BB10LibraryController::removeListRecords(const QVariantList& records)
{if(m_visible)confirmRemoval(m_kind==BB10_LIBRARY_BOOKMARKS,records);}
void BB10LibraryController::confirmRemoval(bool bookmarks,const QVariantList& records)
{
    if(!m_ready || m_confirm || records.isEmpty())return;
    SystemDialog* dialog=new SystemDialog(this);
    dialog->setTitle(bookmarks?tr("Delete Bookmark"):tr("Delete from History"));
    dialog->setBody(tr("Delete %1 selected items?").arg(records.size()));
    dialog->confirmButton()->setLabel(tr("Delete"));dialog->cancelButton()->setLabel(tr("Cancel"));
    if(!connect(dialog,SIGNAL(finished(bb::system::SystemUiResult::Type)),this,SLOT(removeConfirmed(bb::system::SystemUiResult::Type)))){delete dialog;return;}
    m_pendingRemoval=records;m_removeBookmarks=bookmarks;m_confirm=dialog;dialog->show();
}
void BB10LibraryController::removeConfirmed(SystemUiResult::Type result)
{
    if(!m_confirm || sender()!=m_confirm)return;
    m_confirm->deleteLater();m_confirm=0;
    if(result==SystemUiResult::ConfirmButtonSelection)emit requestDelete(m_removeBookmarks,m_pendingRemoval);
    m_pendingRemoval.clear();
}
void BB10LibraryController::historyRemoved(QVariantList records)
{
    SystemToast* toast=new SystemToast(this);toast->setBody(tr("History cleared"));toast->button()->setLabel(tr("Undo"));
    toast->setProperty("removed",records);
    connect(toast,SIGNAL(finished(bb::system::SystemUiResult::Type)),this,SLOT(undoFinished(bb::system::SystemUiResult::Type)));toast->show();
}
void BB10LibraryController::undoFinished(SystemUiResult::Type result)
{
    SystemToast* toast=qobject_cast<SystemToast*>(sender());if(!toast)return;
    if(result==SystemUiResult::ButtonSelection)emit requestRestore(toast->property("removed").toList());
    toast->deleteLater();
}
void BB10LibraryController::workerChanged(int operation,bool ok)
{
    if(operation==1 || !ok){
        SystemToast* toast=new SystemToast(this);
        toast->setBody(operation==1?(ok?tr("Bookmark Added"):tr("The bookmark could not be saved")):operation==4?tr("Could not restore history"):tr("Could not delete the selected items"));
        connect(toast,SIGNAL(finished(bb::system::SystemUiResult::Type)),toast,SLOT(deleteLater()));toast->show();
    }
    const int changedKind=(operation==3 || operation==4?BB10_LIBRARY_HISTORY:BB10_LIBRARY_BOOKMARKS);
    if(ok && m_visible && m_kind==changedKind)show((BB10LibraryKind)m_kind);
}
void BB10LibraryController::back()
{
    // Let the list unwind selection, search and day filters first.
    if(m_visible && m_panel && !m_confirm)m_panel->closeClicked();
}
void BB10LibraryController::leavePanel()
{
    if(!m_visible)return;
    const bool history=m_kind==BB10_LIBRARY_HISTORY;
    hide();
    emit returnToDrawer(history);
}
void BB10LibraryController::hide()
{
    if(m_confirm){m_confirm->disconnect(this);m_confirm->cancel();m_confirm->deleteLater();m_confirm=0;}
    m_pendingRemoval.clear();m_records.clear();
    if(m_panel)m_panel->hidePanel();
    setVisible(false);
}
