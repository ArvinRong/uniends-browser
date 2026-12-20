#ifndef BB10_LIBRARY_ITEMS_H
#define BB10_LIBRARY_ITEMS_H
#include "browser-library-chrome.h"
#include <bb/cascades/ActionItem>
#include <bb/cascades/ActionSet>
#include <bb/cascades/ArrayDataModel>
#include <bb/cascades/ListItemProvider>
#include <bb/cascades/ListView>
#include <QtCore/QCoreApplication>

namespace LibraryItems {
using namespace LibraryChrome;
inline QString translated(const char* s){return QCoreApplication::translate("BB10LibraryPanel",s);}
class Model : public ArrayDataModel {
public:
    QString itemType(const QVariantList& path){return data(path).toMap().value("kind").toString();}
};
class Item : public Container {
public:
    Item(const QString& type,QObject* panel):picture(0),subtitle(0),stamp(0),selectAction(0),tagAction(0){
        setLayout(DockLayout::create());const bool tile=type=="tile",group=type=="group",bookmark=type=="bookmark";
        Container* body=tile?column():row();body->setHorizontalAlignment(HorizontalAlignment::Fill);
        if(tile){
            setBackground(Color::fromARGB(0xff151515));picture=ImageView::create();picture->setHorizontalAlignment(HorizontalAlignment::Fill);picture->setVerticalAlignment(VerticalAlignment::Fill);add(picture);
            body->setLeftPadding(14);body->setBottomPadding(12);body->setRightPadding(10);body->setVerticalAlignment(VerticalAlignment::Bottom);
        }else{
            height(this,group?98:99);body->setVerticalAlignment(VerticalAlignment::Fill);
            if(!group){picture=ImageView::create();width(picture,108);picture->setVerticalAlignment(VerticalAlignment::Fill);body->add(picture);}
            Container* divider=Container::create();height(divider,1);divider->setHorizontalAlignment(HorizontalAlignment::Fill);divider->setVerticalAlignment(VerticalAlignment::Bottom);divider->setBackground(Color::fromARGB(0xff333333));add(divider);
        }
        add(body);Container* words=column();if(!tile){grow(words);words->setLeftPadding(17);words->setRightPadding(12);words->setVerticalAlignment(VerticalAlignment::Center);}body->add(words);
        title=label(tile?FontSize::XSmall:FontSize::Default);
        if(tile)title->textStyle()->setFontWeight(FontWeight::Bold);
        words->add(title);
        if(!bookmark){Container* line=row();words->add(line);subtitle=label(tile?FontSize::XXSmall:FontSize::Small,tile?0xffeeeeee:0xffa7bbbd);
            grow(subtitle);line->add(subtitle);if(!tile && !group){stamp=label(FontSize::XXSmall,0xffaaaaaa);stamp->setVerticalAlignment(VerticalAlignment::Bottom);line->add(stamp);}}
        if(!group){
            ActionSet* menu=ActionSet::create();
            selectAction=ActionItem::create().title(translated("Select Items"));menu->add(selectAction);
            QObject::connect(selectAction,SIGNAL(triggered()),panel,SLOT(selectItem()));
            if(tile || bookmark){tagAction=ActionItem::create().title(translated("Edit tag"));menu->add(tagAction);QObject::connect(tagAction,SIGNAL(triggered()),panel,SLOT(editTag()));}
            addActionSet(menu);
        }
    }
    void update(const QString& type,const QVariantMap& data){
        QString heading=data.value("title").toString();
        title->setText(heading);
        if(subtitle){QString s=data.value("detail").toString();subtitle->setText(s);subtitle->setVisible(!s.isEmpty());}
        if(stamp)stamp->setText(data.value("status").toString());
        if(picture){const QByteArray encoded=data.value("thumbnail").toByteArray();
            if(encoded.isEmpty()){picture->setScalingMethod(ScalingMethod::AspectFit);picture->setImage(icon(type=="history"?Globe:Star));}
            else{picture->setScalingMethod(ScalingMethod::AspectFill);picture->setImage(Image(encoded));}
            }
        setBackground(Color::fromARGB(data.value("checked").toBool()?0xff155d88:type=="tile"?0xff171717:0xff000000));
        if(selectAction)selectAction->setProperty("source",data.value("source"));
        if(tagAction)tagAction->setProperty("source",data.value("source"));
        accessibility()->setName(heading);
    }
private:
    ImageView* picture;Label *title,*subtitle,*stamp;ActionItem *selectAction,*tagAction;
};
class Provider : public ListItemProvider {
public:
    explicit Provider(QObject* panel):m_panel(panel){}
    VisualNode* createItem(ListView*,const QString& type){return new Item(type,m_panel);}
    void updateItem(ListView*,VisualNode* node,const QString& type,const QVariantList&,const QVariant& value){static_cast<Item*>(node)->update(type,value.toMap());}
private:
    QObject* m_panel;
};
}
#endif
