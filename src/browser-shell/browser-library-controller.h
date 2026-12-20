#ifndef BB10_BROWSER_LIBRARY_CONTROLLER_H
#define BB10_BROWSER_LIBRARY_CONTROLLER_H

#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QThread>
#include <QtCore/QVariant>
#include <QtCore/QUrl>
#include <QtCore/QSet>
#include <bb/system/SystemUiResult>

extern "C" {
#include "browser-library-panel-model.h"
}

class BB10LibraryPanel;
namespace bb { namespace cascades { class Container; } }
namespace bb { namespace system { class SystemDialog; } }

/* Owns the SQLite store on its own thread (the store is single-threaded and
 * must not block the UI). All slots run on that thread; results come back
 * through queued value signals, including the nine most recent visits. */
class BB10LibraryWorker : public QObject {
    Q_OBJECT
public:
    BB10LibraryWorker();
    ~BB10LibraryWorker();
public slots:
    void open(const QString& path);
    void visit(const QString& url,const QString& title,qint64 timestampMs);
    void bookmarkPut(const QString& url,const QString& title,qint64 timestampMs);
    void removeRecords(bool bookmarks,const QVariantList& records);
    void load(quint64 ticket,int kind);
    void recent();
    void restoreHistory(QVariantList records);
    void writeThumbnail(QUrl url,QByteArray thumbnail);
signals:
    void opened(bool ok);
    void removedHistory(QVariantList records);
    void loaded(quint64 ticket,int kind,bool ok,QVariantList records);
    void recentLoaded(QVariantList records);
    void changed(int operation,bool ok);
private:
    BB10BrowserStore* m_store;
    QString m_thumbnails;
    QSet<QString> m_homeKeys;
};

/* Bookmarks and history for the browser: records visits, saves bookmarks and
 * presents both lists in BB10LibraryPanel using monotonically increasing tickets so
 * late or repeated results cannot replace what is shown. The host places
 * root() over the page area, forwards menu actions and navigates to
 * openRequested(). URLs are stored only if they are http(s) with a host and
 * no user info. Cascades UI thread only. */
class BB10LibraryController : public QObject {
    Q_OBJECT
public:
    explicit BB10LibraryController(const QString& databasePath,QObject* parent=0);
    ~BB10LibraryController();
    bool isValid() const;
    /* True once the database opened; lists and saving need it. */
    bool isReady() const { return m_ready; }
    bool isVisible() const { return m_visible; }
    bb::cascades::Container* root() const;
public slots:
    void showBookmarks();
    void showHistory();
    void hide();
    void back();
    void startSelection();
    void removeHomeRecords(const QVariantList& records);
    /* Called after a main-frame load committed and finished successfully. */
    void recordVisit(const QString& url,const QString& title);
    void addBookmark(const QString& url,const QString& title);
signals:
    void readyChanged(bool ready);
    void visibleChanged(bool visible);
    void returnToDrawer(bool history);
    void recentChanged(QVariantList records);
    void saveThumbnail(QUrl url,QByteArray thumbnail);
    /* The user chose a row; the URL comes from the store, validate it again. */
    void openRequested(const QString& url);
    /* Internal, queued to the worker thread. */
    void requestOpen(const QString& path);
    void requestVisit(const QString& url,const QString& title,qint64 timestampMs);
    void requestBookmarkPut(const QString& url,const QString& title,qint64 timestampMs);
    void requestDelete(bool bookmarks,QVariantList records);
    void requestLoad(quint64 ticket,int kind);
    void requestRestore(QVariantList records);
private slots:
    void leavePanel();
    void workerOpened(bool ok);
    void historyRemoved(QVariantList records);
    void undoFinished(bb::system::SystemUiResult::Type result);
    void workerLoaded(quint64 ticket,int kind,bool ok,QVariantList records);
    void workerChanged(int operation,bool ok);
    void openRow(quint64 lifetime,quint64 ticket,quint64 revision,int row);
    void removeListRecords(const QVariantList& records);
    void removeConfirmed(bb::system::SystemUiResult::Type result);
private:
    void show(BB10LibraryKind kind);
    void confirmRemoval(bool bookmarks,const QVariantList& records);
    void setVisible(bool visible);
    static bool storable(const QString& url);
    QThread m_thread;
    BB10LibraryWorker* m_worker;
    quint64 m_ticket;
    int m_kind;
    QVariantList m_records;
    BB10LibraryPanel* m_panel;
    bb::system::SystemDialog* m_confirm;
    bool m_ready,m_visible;
    QVariantList m_pendingRemoval;
    bool m_removeBookmarks;
};

#endif
