#include "browser-option-menu.h"
#include <bb/cascades/Application>
#include <bb/cascades/ArrayDataModel>
#include <bb/cascades/Color>
#include <bb/cascades/ColorTheme>
#include <bb/cascades/Theme>
#include <bb/cascades/ThemeSupport>
#include <bb/cascades/VisualStyle>
#include <bb/cascades/Button>
#include <bb/cascades/Container>
#include <bb/cascades/CustomListItem>
#include <bb/cascades/DockLayout>
#include <bb/cascades/Label>
#include <bb/cascades/SystemDefaults>
#include <bb/cascades/TextAlign>
#include <bb/cascades/TextStyle>
#include <bb/cascades/Dialog>
#include <bb/cascades/Header>
#include <bb/cascades/HorizontalAlignment>
#include <bb/cascades/ListItemProvider>
#include <bb/cascades/ListView>
#include <bb/cascades/ScrollAnimation>
#include <bb/cascades/StackLayout>
#include <bb/cascades/StackLayoutProperties>
#include <bb/cascades/TextFormat>
#include <bb/cascades/VerticalAlignment>

using namespace bb::cascades;

/* Keep one pathological label from producing an unbounded row. */
static const int kMaxLabel=500;
static const char kHeader[]="header";

namespace {

/* SystemDefaults::Paints::containerBackground() is transparent inside a
 * Dialog (seen on Q10: the web page showed through and text was hard to
 * read), so paint an opaque background that follows the app's theme. */
Color opaqueBackground()
{
    Application* app=Application::instance();
    ThemeSupport* support=app ? app->themeSupport() : 0;
    Theme* theme=support ? support->theme() : 0;
    ColorTheme* colors=theme ? theme->colorTheme() : 0;
    bool bright=colors && colors->style()==VisualStyle::Bright;
    return Color::fromARGB(bright ? 0xfff8f8f8 : 0xff121212);
}

/* Rows are QVariantMaps: title, enabled, header, selected. */
class OptionModel : public ArrayDataModel {
public:
    explicit OptionModel(QObject* parent):ArrayDataModel(parent) {}
    QString itemType(const QVariantList& indexPath)
    {
        if(indexPath.size()!=1)return QString();
        return value(indexPath.first().toInt()).toMap().value("header").toBool() ? QString::fromLatin1(kHeader) : QString::fromLatin1("item");
    }
};

class OptionItemProvider : public ListItemProvider {
public:
    explicit OptionItemProvider(QObject* parent):ListItemProvider(parent) {}
    VisualNode* createItem(ListView*,const QString& type)
    {
        if(type==QLatin1String(kHeader))return Header::create();
        /* Centred option text needs a custom row: StandardListItem has no
         * text alignment. Child 0 is the option text, child 1 the mark. */
        Container* row=Container::create().layout(DockLayout::create());
        row->setHorizontalAlignment(HorizontalAlignment::Fill);
        row->setTopPadding(28);row->setBottomPadding(28);row->setLeftPadding(24);row->setRightPadding(24);
        Label* text=Label::create();
        text->setTextFormat(TextFormat::Plain); /* page text, never markup */
        text->textStyle()->setBase(SystemDefaults::TextStyles::primaryText());
        text->textStyle()->setTextAlign(TextAlign::Center);
        text->setHorizontalAlignment(HorizontalAlignment::Center);text->setVerticalAlignment(VerticalAlignment::Center);
        Label* mark=Label::create();
        mark->setHorizontalAlignment(HorizontalAlignment::Right);mark->setVerticalAlignment(VerticalAlignment::Center);
        row->add(text);row->add(mark);
        CustomListItem* item=CustomListItem::create();
        item->setContent(row);
        return item;
    }
    void updateItem(ListView*,VisualNode* node,const QString& type,const QVariantList&,const QVariant& data)
    {
        QVariantMap row=data.toMap();
        if(type==QLatin1String(kHeader)){
            if(Header* header=qobject_cast<Header*>(node))header->setTitle(row.value("title").toString());
            return;
        }
        CustomListItem* item=qobject_cast<CustomListItem*>(node);
        Container* content=item ? qobject_cast<Container*>(item->content()) : 0;
        Label* text=content && content->count()==2 ? qobject_cast<Label*>(content->at(0)) : 0;
        Label* mark=content && content->count()==2 ? qobject_cast<Label*>(content->at(1)) : 0;
        if(!text || !mark)return;
        bool enabled=row.value("enabled").toBool();
        text->setText(row.value("title").toString());
        mark->setText(row.value("selected").toBool() ? QString::fromUtf8("✓") : QString());
        item->setEnabled(enabled);content->setOpacity(enabled ? 1.0f : 0.4f);
    }
};

}

BB10OptionMenuPresenter::BB10OptionMenuPresenter(QObject* parent)
    :QObject(parent),m_serial(0),m_current(-1),m_dialog(0),m_listView(0),m_model(0) {}

BB10OptionMenuPresenter::~BB10OptionMenuPresenter()
{
    /* The engine closes its popup when the view goes away. */
    if(m_dialog){m_dialog->disconnect(this);m_dialog->close();}
}

void BB10OptionMenuPresenter::dismiss()
{
    if(m_dialog){m_dialog->disconnect(this);m_dialog->close();m_dialog->deleteLater();}
    m_dialog=0;m_listView=0;m_model=0;m_serial=0;m_current=-1;
    emit activeChanged(false);
}

void BB10OptionMenuPresenter::sync(const BB10OptionMenuRequest& pending)
{
    if(pending.serial==m_serial)return;
    if(m_serial)dismiss();
    if(!pending.serial || pending.items.isEmpty())return;

    Dialog* dialog=Dialog::create();dialog->setParent(this);
    OptionModel* model=new OptionModel(dialog);
    int current=-1;
    for(int i=0;i<pending.items.size();++i){
        const BB10OptionMenuItem& item=pending.items.at(i);
        QVariantMap row;
        row["title"]=item.label.left(kMaxLabel);
        row["header"]=item.groupLabel;
        row["enabled"]=item.enabled && !item.groupLabel;
        row["selected"]=item.selected && !item.groupLabel;
        if(item.selected && !item.groupLabel && current<0)current=i;
        model->append(row);
    }
    ListView* listView=ListView::create();
    listView->setDataModel(model);
    listView->setListItemProvider(new OptionItemProvider(listView));
    listView->setLayoutProperties(StackLayoutProperties::create().spaceQuota(1));
    Button* cancel=Button::create().text(tr("Cancel"));
    cancel->setHorizontalAlignment(HorizontalAlignment::Fill);
    Container* root=Container::create().layout(StackLayout::create());
    root->setBackground(opaqueBackground());
    root->setHorizontalAlignment(HorizontalAlignment::Fill);root->setVerticalAlignment(VerticalAlignment::Fill);
    root->add(listView);root->add(cancel);
    dialog->setContent(root);

    bool ok=connect(listView,SIGNAL(triggered(QVariantList)),this,SLOT(rowTriggered(QVariantList)))
        && connect(cancel,SIGNAL(clicked()),this,SLOT(cancelClicked()))
        && connect(dialog,SIGNAL(opened()),this,SLOT(listOpened()));
    if(!ok){delete dialog;return;} /* the engine keeps the popup; the host may retry */
    m_dialog=dialog;m_listView=listView;m_model=model;m_serial=pending.serial;m_current=current;
    emit activeChanged(true);
    m_dialog->open();
}

void BB10OptionMenuPresenter::listOpened()
{
    if(m_listView && m_current>=0)
        m_listView->scrollToItem(QVariantList()<<m_current,ScrollAnimation::None);
}

void BB10OptionMenuPresenter::rowTriggered(QVariantList indexPath)
{
    if(!m_model || indexPath.size()!=1)return;
    int row=indexPath.first().toInt();
    if(row<0 || row>=m_model->size())return;
    QVariantMap data=m_model->value(row).toMap();
    /* Headers and disabled options are not choices; keep the list open. */
    if(data.value("header").toBool() || !data.value("enabled").toBool())return;
    finish(row);
}

void BB10OptionMenuPresenter::cancelClicked()
{
    finish(-1);
}

void BB10OptionMenuPresenter::finish(int index)
{
    if(!m_dialog)return;
    Dialog* dialog=m_dialog;
    unsigned serial=m_serial;
    m_dialog=0;m_listView=0;m_model=0;m_serial=0;m_current=-1;
    dialog->disconnect(this);dialog->close();dialog->deleteLater();
    emit chosen(serial,index);
    emit activeChanged(false);
}
