#include "browser-library-panel.h"
#include "browser-library-items.h"
#include "browser-bookmark-tags.h"
#include <bb/cascades/Button>
#include <bb/cascades/GridListLayout>
#include <bb/cascades/StackListLayout>
#include <bb/cascades/SegmentedControl>
#include <bb/cascades/TextField>
#include <bb/system/SystemPrompt>
#include <bb/system/SystemUiInputField>
#include <QtCore/QDateTime>
#include <QtCore/QLocale>
#include <QtCore/QUrl>

using namespace bb::cascades;
using namespace LibraryChrome;
namespace {
QString text(const char* s){return LibraryItems::translated(s);}
QString monthDay(QDate date){return QLocale().toString(date,QLocale().language()==QLocale::Chinese?QString::fromUtf8("M月d日"):QString::fromLatin1("MMM d"));}
QString historyGroup(QDate date,QDate today,QString& heading,QString& sub){
    const int age=date.daysTo(today);
    if(age<7){heading=age==0?text("Today"):age==1?text("Yesterday"):QLocale().dayName(date.dayOfWeek(),QLocale::LongFormat);
        sub=monthDay(date);return date.toString(Qt::ISODate);}
    const QDate start=today.addDays(1-today.dayOfWeek());
    if(date>=start.addDays(-7)){heading=text("Last Week");return "lastWeek";}
    heading=QLocale().monthName(date.month(),QLocale::LongFormat);
    if(date.year()!=today.year())heading+=QString(" %1").arg(date.year());
    return date.toString("yyyy-MM");
}
}
BB10LibraryPanel::BB10LibraryPanel(quint64 lifetime,QObject *parent)
    :QObject(parent),m_grid(true),m_gridApplied(false),m_searching(false),m_kind(Bookmarks),m_selecting(false),m_fixturePage(false),
    m_lifetime(lifetime),m_lastTicket(0),m_ticket(0),m_revision(0),m_rows(0),m_valid(false),m_active(false),m_interactive(false)
{
    if(!lifetime)return;
    QSettings prefs(bookmarkPreferences(),QSettings::IniFormat);m_grid=prefs.value("grid",true).toBool();
    Container* root=column();m_root=root;root->setBackground(Color::Black);
    m_header=header(QString(),&m_heading);root->add(m_header);
    m_segmentsBar=column();height(m_segmentsBar,90);m_segmentsBar->setTopPadding(11);m_segmentsBar->setLeftPadding(12);m_segmentsBar->setRightPadding(12);
    m_segments=SegmentedControl::create().add(text("Bookmarks")).add(text("Tag View"));m_segments->setSelectedIndex(0);m_segmentsBar->add(m_segments);root->add(m_segmentsBar);
    m_filter=TextField::create();m_filter->setHintText(text("Search"));root->add(m_filter);
    m_status=label();m_status->setHorizontalAlignment(HorizontalAlignment::Center);root->add(m_status);
    m_list=ListView::create();m_list->setHorizontalAlignment(HorizontalAlignment::Fill);m_data=new LibraryItems::Model();m_list->setDataModel(m_data);
    m_list->setListItemProvider(new LibraryItems::Provider(this));grow(m_list);root->add(m_list);
    Container* pages=row();m_previous=Button::create().text(text("Previous Page"));m_next=Button::create().text(text("Next Page"));
    m_fixtureSelect=Button::create().text(text("Select Items"));pages->add(m_previous);pages->add(m_next);pages->add(m_fixtureSelect);root->add(pages);
    m_back=action(Back,text("Back"));Container* center=0;root->add(footer(m_back,&center));
    m_search=action(Search,text("Search"));m_searchCell=slot(center,m_search);
    m_layout=action(List,text("List View"));m_layoutCell=slot(center,m_layout);
    m_trash=action(Trash,text("Delete"));m_trashCell=slot(center,m_trash);
    bool ok=connect(m_list,SIGNAL(triggered(QVariantList)),this,SLOT(rowTriggered(QVariantList)));
    ok &=connect(m_filter,SIGNAL(textChanging(QString)),this,SLOT(filterChanged()));
    ok &=connect(m_fixtureSelect,SIGNAL(clicked()),this,SLOT(startSelection()));
    ok &=connect(m_previous,SIGNAL(clicked()),this,SLOT(previousPage()));ok &=connect(m_next,SIGNAL(clicked()),this,SLOT(nextPage()));
    ok &=connect(m_back,SIGNAL(clicked()),this,SLOT(closeClicked()));ok &=connect(m_search,SIGNAL(clicked()),this,SLOT(toggleSearch()));
    ok &=connect(m_layout,SIGNAL(clicked()),this,SLOT(toggleLayout()));ok &=connect(m_trash,SIGNAL(clicked()),this,SLOT(trashClicked()));
    ok &=connect(m_segments,SIGNAL(selectedIndexChanged(int)),this,SLOT(changeSegment(int)));
    m_valid=ok;clearRows();root->setVisible(false);
}
bool BB10LibraryPanel::isValid() const {return m_valid && !m_root.isNull();}
Container* BB10LibraryPanel::root() const {return m_root.data();}
void BB10LibraryPanel::clearRows()
{
    m_entries.clear();m_selected.clear();m_data->clear();m_rows=0;m_day.clear();
    m_selecting=false;m_fixturePage=false;m_interactive=false;m_searching=false;m_groupTitle.clear();m_segments->setSelectedIndex(0);
    m_previous->setVisible(false);m_next->setVisible(false);m_filter->setText(QString());
    updateActions();
}
void BB10LibraryPanel::updateActions()
{
    m_heading->setText(m_selecting?text(QT_TRANSLATE_NOOP("BB10LibraryPanel","Selected: %1")).arg(m_selected.size()):
                       (m_day.isEmpty()?(m_kind==Bookmarks?text(QT_TRANSLATE_NOOP("BB10LibraryPanel","Bookmarks")):text(QT_TRANSLATE_NOOP("BB10LibraryPanel","History"))):m_day));
    bool segments=m_kind==Bookmarks && m_day.isEmpty() && !m_selecting && !m_fixturePage;
    m_segmentsBar->setVisible(segments);m_header->setVisible(!segments);
    if(!m_day.isEmpty() && !m_selecting)m_heading->setText(m_groupTitle);
    m_filter->setVisible(m_searching);m_searchCell->setVisible(!m_selecting);
    m_layoutCell->setVisible(!m_selecting && m_kind==Bookmarks && !m_fixturePage && !(m_segments->selectedIndex()==1 && m_day.isEmpty()));
    paintButton(m_layout,m_grid?List:Grid);m_layout->accessibility()->setName(text(m_grid?"List View":"Grid View"));
    m_trashCell->setVisible(m_selecting || m_kind==History);m_trash->setEnabled(m_selecting?!m_selected.isEmpty():m_data->size()>0);
    m_trashCell->setOpacity(m_trash->isEnabled()?1.0f:0.4f);m_fixtureSelect->setVisible(m_fixturePage && !m_selecting);
}
bool BB10LibraryPanel::showLoading(quint64 ticket,quint64 revision,Kind kind)
{
    if(!isValid() || !ticket || !revision || ticket<=m_lastTicket || (kind!=Bookmarks && kind!=History))return false;
    const bool refresh=m_active && m_kind==kind;
    const QString group=refresh?m_day:QString(),heading=refresh?m_groupTitle:QString(),query=refresh?m_filter->text():QString();
    const bool searching=refresh && m_searching;const int segment=refresh?m_segments->selectedIndex():0;
    m_lastTicket=ticket;m_ticket=ticket;m_revision=revision;m_active=true;m_kind=kind;clearRows();
    m_day=group;m_groupTitle=heading;m_searching=searching;m_filter->setText(query);m_segments->setSelectedIndex(segment);updateActions();
    m_status->setText(text(QT_TRANSLATE_NOOP("BB10LibraryPanel","Loading...")));m_status->setVisible(true);m_root->setVisible(true);return true;
}
bool BB10LibraryPanel::accepts(quint64 ticket,quint64 revision) const
{return isValid() && m_active && ticket==m_ticket && revision>m_revision;}
bool BB10LibraryPanel::showRecords(quint64 ticket,quint64 revision,const QVariantList& entries)
{
    if(!accepts(ticket,revision))return false;
    m_revision=revision;m_entries=entries;m_rows=entries.size();m_interactive=true;rebuildList();return true;
}
bool BB10LibraryPanel::showPage(quint64 ticket,quint64 revision,int page,bool previous,bool next,const QList<BB10LibraryPanelEntry>& entries)
{
    if(!accepts(ticket,revision) || page<0 || previous!=(page>0) || entries.size()>PageSize ||
       (next && entries.size()!=PageSize) || (previous && entries.isEmpty()))return false;
    QVariantList rows;
    foreach(const BB10LibraryPanelEntry& entry,entries){
        QVariantMap data;data["title"]=entry.title;data["url"]=entry.address;rows.append(data);
    }
    m_fixturePage=true;
    if(!showRecords(ticket,revision,rows))return false;
    m_previous->setVisible(previous);m_next->setVisible(next);return true;
}
void BB10LibraryPanel::rebuildList()
{
    m_list->clearSelection();m_data->clear();
    const QString query=m_filter->text().trimmed();
    const bool groups=m_kind==History || m_segments->selectedIndex()==1;
    const bool showGroups=groups && m_day.isEmpty() && query.isEmpty() && !m_selecting && !m_fixturePage;
    const bool tiles=m_kind==Bookmarks && m_grid && !showGroups && !m_fixturePage;
    if(tiles!=m_gridApplied){
        if(tiles){GridListLayout* grid=new GridListLayout();grid->setColumnCount(3);grid->setCellAspectRatio(1);grid->setHorizontalCellSpacing(8);grid->setVerticalCellSpacing(8);m_list->setLayout(grid);}
        else m_list->setLayout(new StackListLayout());
        m_gridApplied=tiles;
    }
    QVariantList visible;QSet<QString> seen;const QDate today=QDate::currentDate();
    for(int i=0;i<m_entries.size();++i){
        QVariantMap data=m_entries.at(i).toMap();const QDateTime when=QDateTime::fromMSecsSinceEpoch(data.value("time").toLongLong());
        QString key,heading,sub;
        if(m_kind==History)key=historyGroup(when.date(),today,heading,sub);
        else if(groups){const QString tag=data.value("tag").toString();key="tag/"+tag;heading=tag.isEmpty()?text("Untagged"):tag;}
        if(showGroups){
            if(seen.contains(key))continue;
            seen.insert(key);QVariantMap group;group["day"]=key;group["title"]=heading;group["detail"]=sub;
            group["heading"]=sub.isEmpty()?heading:sub;group["kind"]="group";visible.append(group);continue;
        }
        if(!m_day.isEmpty() && m_day!=key)continue;
        QString title=data.value("title").toString().simplified(),url=data.value("url").toString();
        if(!query.isEmpty() && !title.contains(query,Qt::CaseInsensitive) && !url.contains(query,Qt::CaseInsensitive))continue;
        data["checked"]=m_selected.contains(i);data["source"]=i;data["title"]=title.isEmpty()?text("Untitled"):title;
        data["kind"]=tiles?"tile":m_kind==History?"history":"bookmark";
        data["detail"]=QUrl(url).toString(QUrl::RemoveScheme|QUrl::RemoveUserInfo).remove(QRegExp("^//"));
        if(m_kind==History && !m_fixturePage)data["status"]=QString::fromUtf8("◷ ")+QLocale().toString(when,QLocale().language()==QLocale::Chinese?QString::fromUtf8("yyyy年M月d日 H:mm"):QString("MMM d, yyyy H:mm"));
        visible.append(data);
    }
    m_data->append(visible);
    for(int i=0;i<visible.size();++i)
        if(m_selected.contains(visible.at(i).toMap().value("source",-1).toInt()))
            m_list->select(QVariantList()<<i,true);
    m_status->setText(text(QT_TRANSLATE_NOOP("BB10LibraryPanel","No items")));m_status->setVisible(visible.isEmpty() && (m_searching || m_fixturePage));updateActions();
}
bool BB10LibraryPanel::showError(quint64 ticket,quint64 revision,const QString& message)
{
    if(!accepts(ticket,revision))return false;
    m_revision=revision;clearRows();m_status->setText(message.isEmpty()?text(QT_TRANSLATE_NOOP("BB10LibraryPanel","Could not load the list")):message);m_status->setVisible(true);return true;
}
void BB10LibraryPanel::hidePanel()
{if(isValid()){m_active=false;m_ticket=0;m_revision=0;clearRows();m_root->setVisible(false);}}
void BB10LibraryPanel::filterChanged(){if(m_active && m_interactive)rebuildList();}
void BB10LibraryPanel::rowTriggered(QVariantList path)
{
    if(!m_active || !m_interactive || path.size()!=1)return;
    QVariantMap data=m_data->data(path).toMap();
    if(data.contains("day")){m_groupTitle=data.value("heading").toString();m_day=data.value("day").toString();rebuildList();return;}
    const int row=data.value("source",-1).toInt();if(row<0 || row>=m_entries.size())return;
    if(m_selecting){
        if(m_selected.contains(row))m_selected.remove(row);
        else if(m_fixturePage){m_selected.clear();m_selected.insert(row);rebuildList();return;}
        else m_selected.insert(row);
        data["checked"]=m_selected.contains(row);m_data->replace(path.first().toInt(),data);
        m_list->select(path,m_selected.contains(row));updateActions();return;
    }
    emit openRequested(m_lifetime,m_ticket,m_revision,row);
}
void BB10LibraryPanel::startSelection()
{if(m_active && m_interactive){m_selecting=true;rebuildList();}}
void BB10LibraryPanel::cancelSelection()
{m_selecting=false;m_selected.clear();rebuildList();}
void BB10LibraryPanel::deleteSelection()
{
    if(!m_selecting || m_selected.isEmpty())return;
    if(m_fixturePage){emit removeRequested(m_lifetime,m_ticket,m_revision,*m_selected.constBegin());return;}
    QVariantList records;
    foreach(int row,m_selected)records.append(m_entries.at(row));
    emit deleteRecordsRequested(records);
}
void BB10LibraryPanel::previousPage()
{if(m_active && m_interactive && m_previous->isVisible())emit pageRequested(m_lifetime,m_ticket,m_revision,-1);}
void BB10LibraryPanel::nextPage()
{if(m_active && m_interactive && m_next->isVisible())emit pageRequested(m_lifetime,m_ticket,m_revision,1);}
void BB10LibraryPanel::closeClicked()
{
    if(!m_active)return;
    if(m_selecting){cancelSelection();return;}
    if(m_searching){toggleSearch();return;}
    if(!m_day.isEmpty()){m_day.clear();m_groupTitle.clear();rebuildList();return;}
    emit closeRequested(m_lifetime,m_ticket,m_revision);
}

void BB10LibraryPanel::toggleSearch(){
    m_searching=!m_searching;if(!m_searching)m_filter->setText(QString());rebuildList();if(m_searching)m_filter->requestFocus();
}
void BB10LibraryPanel::toggleLayout(){
    m_grid=!m_grid;QSettings prefs(bookmarkPreferences(),QSettings::IniFormat);prefs.setValue("grid",m_grid);rebuildList();
}
void BB10LibraryPanel::changeSegment(int){
    if(!m_interactive)return;
    m_day.clear();m_groupTitle.clear();m_selected.clear();rebuildList();
}
void BB10LibraryPanel::trashClicked(){
    if(m_selecting){deleteSelection();return;}
    if(!m_interactive || m_kind!=History)return;
    QVariantList rows;
    if(m_day.isEmpty() && m_filter->text().trimmed().isEmpty())rows=m_entries;
    else for(int i=0;i<m_data->size();++i){int source=m_data->data(QVariantList()<<i).toMap().value("source",-1).toInt();if(source>=0 && source<m_entries.size())rows.append(m_entries.at(source));}
    if(!rows.isEmpty())emit deleteRecordsRequested(rows);
}
void BB10LibraryPanel::selectItem(){
    int source=sender()->property("source").toInt();if(!m_interactive || source<0 || source>=m_entries.size())return;
    m_selected.insert(source);startSelection();
}
void BB10LibraryPanel::editTag(){
    int source=sender()->property("source").toInt();if(!m_interactive || m_kind!=Bookmarks || source<0 || source>=m_entries.size())return;
    const QVariantMap row=m_entries.at(source).toMap();
    bb::system::SystemPrompt* prompt=new bb::system::SystemPrompt(this);prompt->setTitle(text("Edit tag"));prompt->inputField()->setDefaultText(row.value("tag").toString());
    prompt->setProperty("url",row.value("url"));prompt->setProperty("ticket",m_ticket);
    connect(prompt,SIGNAL(finished(bb::system::SystemUiResult::Type)),this,SLOT(tagFinished(bb::system::SystemUiResult::Type)));prompt->show();
}
void BB10LibraryPanel::tagFinished(bb::system::SystemUiResult::Type result){
    bb::system::SystemPrompt* p=qobject_cast<bb::system::SystemPrompt*>(sender());if(!p)return;
    p->deleteLater();if(result!=bb::system::SystemUiResult::ConfirmButtonSelection || !m_active || p->property("ticket").toULongLong()!=m_ticket)return;
    const QString url=p->property("url").toString(),tag=p->inputFieldTextEntry().trimmed().left(100);
    QSettings prefs(bookmarkPreferences(),QSettings::IniFormat);if(tag.isEmpty())prefs.remove(bookmarkTagKey(url));else prefs.setValue(bookmarkTagKey(url),tag);
    for(int i=0;i<m_entries.size();++i){QVariantMap row=m_entries.at(i).toMap();if(row.value("url").toString()==url){row["tag"]=tag;m_entries[i]=row;break;}}
    rebuildList();
}
