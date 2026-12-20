#ifndef BB10_BROWSER_DOWNLOADS_H
#define BB10_BROWSER_DOWNLOADS_H

#include "../bb10-download.h"
#include <bb/system/SystemUiResult>
#include <QtCore/QMap>
#include <QtCore/QVariant>
#include <QtCore/QObject>
#include <QtCore/QStringList>

namespace bb { namespace system { class InvokeManager; class SystemDialog; } }

namespace bb { namespace cascades { class Sheet; class Container; class ListView; class ImageButton; class ArrayDataModel; } }

class BB10BrowserDownloads : public QObject {
    Q_OBJECT
public:
    typedef void (*SetObserver)(BB10DownloadCallback, void *);
    BB10BrowserDownloads(SetObserver observer, QObject *parent);
    ~BB10BrowserDownloads();
    bool active() const { return m_sheet != 0; }
signals:
    void activeChanged(bool active);
public slots:
    void showDownloads();
    void setIncognito(bool enabled);
private slots:
    void rowTriggered(QVariantList path);
    void closePage();
    void pageClosed();
    void clearHistory();
    void confirmClear(bb::system::SystemUiResult::Type result);
    void openFolder();
    void invokeFinished();
private:
    enum State { Running, Complete, Failed, Interrupted };
    struct Entry {
        QString name, path, mime;
        qint64 started;
        State state;
    };
    typedef QMap<QString, Entry> Entries;
    static void receive(void *, const char *, int, const char *, const char *, const char *, int);
    void apply(const QString &id, int event, const QString &name, const QString &path,
               const QString &mime, bool ephemeral);
    void refresh();
    void notify(const QString &message);
    void openFile(const Entry &entry);

    SetObserver m_setObserver;
    Entries m_regular, m_private;
    QString m_storePath;
    bool m_incognito;
    bb::cascades::Sheet *m_sheet;
    bb::cascades::ListView *m_list;
    bb::cascades::ArrayDataModel *m_model;
    bb::cascades::Container *m_empty,*m_folderCell,*m_clearCell;
    bb::cascades::ImageButton *m_clear;
    bb::system::SystemDialog *m_confirm;
    QStringList m_pendingClear;
    bb::system::InvokeManager *m_invoker;
    QStringList m_rows;
};
#endif
