#include "browser-downloads.h"
#include <bb/system/InvokeManager>
#include <bb/system/InvokeRequest>
#include <bb/system/InvokeTargetReply>
#include "browser-library-chrome.h"
#include <bb/system/SystemDialog>
#include <bb/cascades/Sheet>
#include <bb/cascades/Page>
#include <bb/cascades/ListView>
#include <bb/cascades/ListItemProvider>
#include <bb/cascades/StandardListItem>
#include <bb/cascades/ArrayDataModel>
#include <bb/system/SystemToast>
#include <bb/system/SystemUiButton>
#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QSettings>
#include <QtCore/QUrl>
#include <algorithm>

using namespace bb::system;
using namespace bb::cascades;
using namespace LibraryChrome;
class DownloadRows : public ListItemProvider {
public:
    VisualNode* createItem(ListView*,const QString&){return StandardListItem::create();}
    void updateItem(ListView*,VisualNode* node,const QString&,const QVariantList&,const QVariant& item){
        const QVariantMap data=item.toMap();StandardListItem* row=static_cast<StandardListItem*>(node);
        row->setTitle(data.value("name").toString());row->setDescription(data.value("status").toString());row->setStatus(data.value("date").toString());
    }
};

static QString downloadsDirectory()
{
    const QByteArray sandbox = qgetenv("SANDBOX");
    return sandbox.isEmpty() ? QString() :
        QFileInfo(QDir(QString::fromLocal8Bit(sandbox)).filePath("shared/downloads")).canonicalFilePath();
}

BB10BrowserDownloads::BB10BrowserDownloads(SetObserver observer, QObject *parent)
    : QObject(parent), m_setObserver(observer),
      m_storePath(QDir::home().filePath("bb10-browser/downloads.ini")),
      m_incognito(false), m_sheet(0), m_list(0), m_confirm(0), m_invoker(new InvokeManager(this))
{
    QSettings store(m_storePath, QSettings::IniFormat);
    foreach (const QString &id, store.childGroups()) {
        store.beginGroup(id);
        Entry entry;
        entry.name = store.value("name").toString();
        entry.path = store.value("path").toString();
        entry.mime = store.value("mime").toString();
        entry.started = store.value("started").toLongLong();
        int state = store.value("state", Interrupted).toInt();
        entry.state = state == Complete ? Complete : state == Failed ? Failed : Interrupted;
        if (state == Running) store.setValue("state", Interrupted);
        m_regular.insert(id, entry);
        store.endGroup();
    }
    m_setObserver(receive, this);
}

BB10BrowserDownloads::~BB10BrowserDownloads()
{
    m_setObserver(0, 0);
    if(m_confirm){m_confirm->disconnect(this);m_confirm->cancel();}
    if(m_sheet){m_sheet->disconnect(this);delete m_sheet;}
}

void BB10BrowserDownloads::setIncognito(bool enabled)
{
    if (m_incognito == enabled) return;
    m_private.clear();
    m_incognito = enabled;
    m_rows.clear();
    if(m_confirm){m_confirm->disconnect(this);m_confirm->cancel();m_confirm->deleteLater();m_confirm=0;m_pendingClear.clear();}
    if(m_sheet)closePage();
}

void BB10BrowserDownloads::receive(void *context, const char *id, int event, const char *name,
                                   const char *path, const char *mime, int ephemeral)
{
    BB10BrowserDownloads *self = static_cast<BB10BrowserDownloads *>(context);
    self->apply(QString::fromLatin1(id), event, QString::fromUtf8(name),
                QString::fromUtf8(path), QString::fromUtf8(mime), ephemeral != 0);
}

void BB10BrowserDownloads::apply(const QString &id, int event, const QString &name,
                                 const QString &path, const QString &mime, bool ephemeral)
{
    Entries &entries = ephemeral ? m_private : m_regular;
    if (ephemeral && !m_incognito) return;
    if (event == BB10_DOWNLOAD_STARTED) {
        Entry entry;
        entry.started = QDateTime::currentMSecsSinceEpoch();
        entry.state = Running;
        entries.insert(id, entry);
    }
    // An earlier private session may finish after another one was opened.
    Entries::iterator found = entries.find(id);
    if (found == entries.end()) return;
    Entry &entry = found.value();
    if (!name.isEmpty()) entry.name = name;
    if (!path.isEmpty()) entry.path = path;
    if (!mime.isEmpty()) entry.mime = mime;
    if (event == BB10_DOWNLOAD_FINISHED) entry.state = Complete;
    else if (event == BB10_DOWNLOAD_FAILED) entry.state = Failed;
    if (!ephemeral) {
        QSettings store(m_storePath, QSettings::IniFormat);
        store.beginGroup(id);
        store.setValue("started", entry.started);
        store.setValue("state", int(entry.state));
        store.setValue("name", entry.name);
        store.setValue("path", entry.path);
        store.setValue("mime", entry.mime);
        store.endGroup();
        store.sync();
        if (store.status() != QSettings::NoError)
            notify(tr("Download history could not be saved."));
    }
    if (ephemeral != m_incognito) return;
    if (m_sheet) {
        refresh();
    } else if (event == BB10_DOWNLOAD_FINISHED) {
        notify(tr("Downloaded %1").arg(entry.name));
    } else if (event == BB10_DOWNLOAD_FAILED) {
        notify(tr("Download failed. Check your connection and shared storage access."));
    }
}

void BB10BrowserDownloads::showDownloads()
{
    if(m_sheet)return;
    m_sheet=new Sheet();Page* page=new Page();
    Container* root=column();root->setBackground(Color::Black);page->setContent(root);m_sheet->setContent(page);
    root->add(header(tr("Downloads")));
    m_empty=column();grow(m_empty);root->add(m_empty);
    ImageView* globe=ImageView::create().image(icon(Globe));globe->setPreferredSize(134,134);globe->setTopMargin(7);globe->setHorizontalAlignment(HorizontalAlignment::Center);m_empty->add(globe);
    Label* hint=label(FontSize::Small);hint->setText(tr("Files you download while browsing will appear here."));hint->setMultiline(true);hint->setTopMargin(29);hint->setHorizontalAlignment(HorizontalAlignment::Center);m_empty->add(hint);
    m_list=ListView::create();m_list->setHorizontalAlignment(HorizontalAlignment::Fill);m_model=new ArrayDataModel();m_list->setDataModel(m_model);m_list->setListItemProvider(new DownloadRows());grow(m_list);root->add(m_list);
    ImageButton* back=action(Back,tr("Back"));Container* center=0;root->add(footer(back,&center));
    m_clear=action(Trash,tr("Clear download history"));m_clearCell=slot(center,m_clear);
    ImageButton* folder=action(Folder,tr("Open folder"));m_folderCell=slot(center,folder);
    connect(back,SIGNAL(clicked()),this,SLOT(closePage()));connect(m_clear,SIGNAL(clicked()),this,SLOT(clearHistory()));connect(folder,SIGNAL(clicked()),this,SLOT(openFolder()));
    connect(m_list,SIGNAL(triggered(QVariantList)),this,SLOT(rowTriggered(QVariantList)));connect(m_sheet,SIGNAL(closed()),this,SLOT(pageClosed()));
    refresh();emit activeChanged(true);m_sheet->open();
}
void BB10BrowserDownloads::closePage(){if(m_sheet)m_sheet->close();}
void BB10BrowserDownloads::pageClosed(){
    if(!m_sheet || sender()!=m_sheet)return;
    m_sheet->deleteLater();m_sheet=0;m_list=0;m_model=0;emit activeChanged(false);
}
void BB10BrowserDownloads::refresh(){
    const Entries& entries=m_incognito?m_private:m_regular;
    m_rows=entries.keys();
    std::stable_sort(m_rows.begin(),m_rows.end(),[&entries](const QString& a,const QString& b){return entries.constFind(a)->started>entries.constFind(b)->started;});
    m_empty->setVisible(entries.isEmpty());m_list->setVisible(!entries.isEmpty());
    m_folderCell->setVisible(!entries.isEmpty() && !downloadsDirectory().isEmpty());
    QVariantList rows;bool removable=false;

    foreach (const QString &id, m_rows) {
        const Entry &entry = entries.constFind(id).value();
        const bool present = entry.state == Complete && QFileInfo(entry.path).isFile();
        QString status;
        switch (entry.state) {
        case Running: status = tr("Downloading"); break;
        case Complete: status = present ? tr("Completed") : tr("File removed"); break;
        case Failed: status = tr("Failed"); break;
        case Interrupted: status = tr("Interrupted"); break;
        }
        const QString name = entry.name.isEmpty() ? tr("Download") : entry.name;
        const QString date = QDateTime::fromMSecsSinceEpoch(entry.started).toString(Qt::DefaultLocaleShortDate);
        QVariantMap row;row["id"]=id;row["name"]=name;row["date"]=date;row["status"]=status;rows.append(row);
        removable|=entry.state!=Running;
    }
    m_model->clear();m_model->append(rows);m_clear->setEnabled(removable);m_clearCell->setOpacity(removable?1.0f:.4f);
}
void BB10BrowserDownloads::rowTriggered(QVariantList path){
    if(!m_sheet || path.size()!=1)return;
    const QString id=m_model->data(path).toMap().value("id").toString();
    const Entries& entries=m_incognito?m_private:m_regular;
    Entries::const_iterator item=entries.constFind(id);
    if(item!=entries.constEnd() && item->state==Complete)openFile(item.value());
}
void BB10BrowserDownloads::clearHistory(){
    if(m_confirm || !m_sheet)return;
    const Entries& entries=m_incognito?m_private:m_regular;
    m_pendingClear.clear();
    for(Entries::const_iterator i=entries.constBegin();i!=entries.constEnd();++i)if(i->state!=Running)m_pendingClear.append(i.key());
    if(m_pendingClear.isEmpty())return;
    m_confirm=new SystemDialog(this);m_confirm->setTitle(tr("Clear download history"));m_confirm->setBody(tr("Remove these entries from the list? Downloaded files will stay on your device."));
    connect(m_confirm,SIGNAL(finished(bb::system::SystemUiResult::Type)),this,SLOT(confirmClear(bb::system::SystemUiResult::Type)));m_confirm->show();
}
void BB10BrowserDownloads::confirmClear(SystemUiResult::Type result){
    if(sender()!=m_confirm || !m_confirm)return;
    m_confirm->deleteLater();m_confirm=0;
    if(result==SystemUiResult::ConfirmButtonSelection){
        Entries& entries=m_incognito?m_private:m_regular;QSettings store(m_storePath,QSettings::IniFormat);
        foreach(const QString& id,m_pendingClear){entries.remove(id);if(!m_incognito)store.remove(id);}
        if(m_sheet)refresh();
    }
    m_pendingClear.clear();
}

void BB10BrowserDownloads::openFile(const Entry &entry)
{
    QFileInfo info(entry.path);
    QString path = info.canonicalFilePath();
    if (path.isEmpty() || !info.isFile()) {
        notify(tr("The downloaded file is no longer available."));
        return;
    }
    InvokeRequest request;
    request.setAction("bb.action.OPEN");
    request.setUri(QUrl::fromLocalFile(path));
    if (!entry.mime.isEmpty() && entry.mime != QLatin1String("application/octet-stream"))
        request.setMimeType(entry.mime);
    InvokeTargetReply *reply = m_invoker->invoke(request);
    if (reply) {
        reply->setProperty("fileUri", request.uri());
        reply->setProperty("fileMime", request.mimeType());
        connect(reply, SIGNAL(finished()), this, SLOT(invokeFinished()));
    }
    else notify(tr("No application could open this file."));
}

void BB10BrowserDownloads::invokeFinished()
{
    InvokeTargetReply *reply = qobject_cast<InvokeTargetReply *>(sender());
    if (!reply) return;
    if (reply->error() == InvokeReplyError::NoTarget && reply->property("fileUri").isValid()) {
        // Some viewers register only VIEW for a particular type.
        InvokeRequest request;
        request.setAction("bb.action.VIEW");
        request.setUri(reply->property("fileUri").toUrl());
        if (!reply->property("fileMime").toString().isEmpty())
            request.setMimeType(reply->property("fileMime").toString());
        InvokeTargetReply *viewer = m_invoker->invoke(request);
        if (viewer) {
            connect(viewer, SIGNAL(finished()), this, SLOT(invokeFinished()));
            reply->deleteLater();
            return;
        }
    }
    if (reply->error() != InvokeReplyError::None)
        notify(reply->property("folder").toBool() ? tr("File Manager could not open the folder.")
                                                  : tr("No application could open this file."));
    reply->deleteLater();
}

void BB10BrowserDownloads::openFolder()
{
    QString directory = downloadsDirectory();
    if (directory.isEmpty()) { notify(tr("File Manager could not open the folder.")); return; }
    QUrl folder = QUrl::fromEncoded("folder://" + QUrl::toPercentEncoding(directory, "/"));
    InvokeRequest request;
    request.setTarget("sys.perimeterbrowser");
    request.setAction("bb.action.OPEN");
    request.setMimeType("application/vnd.blackberry.folder");
    request.setUri(folder);
    InvokeTargetReply *reply = m_invoker->invoke(request);
    if (!reply) { notify(tr("File Manager could not open the folder.")); return; }
    reply->setProperty("folder", true);
    connect(reply, SIGNAL(finished()), this, SLOT(invokeFinished()));
}

void BB10BrowserDownloads::notify(const QString &message)
{
    SystemToast *toast = new SystemToast(this);
    toast->setBody(message);
    connect(toast, SIGNAL(finished(bb::system::SystemUiResult::Type)), toast, SLOT(deleteLater()));
    toast->show();
}
