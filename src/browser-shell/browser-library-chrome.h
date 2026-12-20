#ifndef BB10_LIBRARY_CHROME_H
#define BB10_LIBRARY_CHROME_H
#include <bb/cascades/AbstractA11yObject>
#include <bb/cascades/Color>
#include <bb/cascades/Container>
#include <bb/cascades/DockLayout>
#include <bb/cascades/ImageButton>
#include <bb/cascades/ImageView>
#include <bb/cascades/Label>
#include <bb/cascades/StackLayout>
#include <bb/cascades/StackLayoutProperties>
#include <bb/cascades/TextFormat>
#include <bb/cascades/TextStyle>
#include <bb/ImageData>
#include <QtCore/QMap>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <cmath>
#include <cstring>

namespace LibraryChrome {
using namespace bb::cascades;
enum Icon { Back, Search, Trash, Grid, List, Select, Star, Globe, Folder, Tag };
inline Container* column(){Container* c=Container::create().layout(StackLayout::create().orientation(LayoutOrientation::TopToBottom));c->setHorizontalAlignment(HorizontalAlignment::Fill);return c;}
inline Container* row(){return Container::create().layout(StackLayout::create().orientation(LayoutOrientation::LeftToRight));}
inline void grow(Control* c){c->setLayoutProperties(StackLayoutProperties::create().spaceQuota(1));}
inline void height(Control* c,int n){c->setMinHeight(n);c->setMaxHeight(n);}
inline void width(Control* c,int n){c->setMinWidth(n);c->setMaxWidth(n);}
inline Label* label(FontSize::Type size=FontSize::Default,unsigned color=0xffeeeeee){
    Label* l=Label::create();l->setTextFormat(TextFormat::Plain);l->setMinWidth(0);
    l->setTopMargin(0);l->setBottomMargin(0);l->textStyle()->setFontSize(size);l->textStyle()->setColor(Color::fromARGB(color));return l;
}
inline Image icon(Icon kind){
    static QMap<int,Image> cache;
    if(cache.contains(kind))return cache[kind];
    QImage bitmap(128,128,QImage::Format_ARGB32_Premultiplied);bitmap.fill(0);
    QPainter p(&bitmap);p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#eeeeee"),7,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    if(kind==Back){p.drawLine(76,31,45,64);p.drawLine(45,64,76,97);}
    if(kind==Search){p.drawEllipse(QRectF(15,12,75,75));p.drawLine(81,80,117,115);}
    if(kind==Trash){p.drawLine(28,35,100,35);p.drawRoundedRect(QRectF(36,41,57,70),4,4);p.drawRoundedRect(QRectF(50,22,30,12),4,4);p.drawLine(55,50,55,101);p.drawLine(74,50,74,101);}
    if(kind==List || kind==Grid){p.setPen(Qt::NoPen);p.setBrush(QColor("#eeeeee"));
        int n=kind==List?3:2;for(int i=0;i<n;++i){int y=18+i*(94/n);p.drawRoundedRect(QRectF(16,y,kind==List?24:43,90/n-3),2,2);p.drawRoundedRect(QRectF(kind==List?46:66,y,kind==List?63:44,90/n-3),2,2);}}
    if(kind==Select){p.drawRect(QRectF(19,19,90,90));p.drawLine(36,65,57,84);p.drawLine(57,84,96,40);}
    if(kind==Folder){QPolygonF poly;poly<<QPointF(12,36)<<QPointF(52,36)<<QPointF(60,46)<<QPointF(116,46)<<QPointF(110,100)<<QPointF(12,100);p.drawPolygon(poly);}
    if(kind==Tag){QPolygonF poly;poly<<QPointF(16,22)<<QPointF(65,22)<<QPointF(113,70)<<QPointF(69,113)<<QPointF(16,60);p.drawPolygon(poly);p.drawEllipse(QPointF(39,42),5,5);}
    if(kind==Globe){p.setPen(QPen(QColor("#383838"),5));p.drawEllipse(QRectF(5,5,118,118));p.drawEllipse(QRectF(32,5,64,118));p.drawLine(64,6,64,122);
        for(int y=27;y<=83;y+=28){QPainterPath path;path.moveTo(y==55?6:14,y);path.quadTo(64,y+32,y==55?122:114,y);p.drawPath(path);}}
    if(kind==Star){p.setPen(Qt::NoPen);p.setBrush(QColor("#282828"));QPolygonF poly;
        for(int i=0;i<10;++i){const double angle=i*3.14159265/5-1.57079633,r=i%2?26:61;poly<<QPointF(64+r*std::cos(angle),64+r*std::sin(angle));}p.drawPolygon(poly);}
    p.end();const QImage rgba=bitmap.rgbSwapped();bb::ImageData data(bb::PixelFormat::RGBA_Premultiplied,128,128);
    for(int y=0;y<128;++y)std::memcpy(data.pixels()+y*data.bytesPerLine(),rgba.constScanLine(y),512);
    const Image result(data);cache.insert(kind,result);return result;
}
inline ImageButton* action(Icon i,const QString& name){
    ImageButton* b=ImageButton::create();b->setProperty("glyph",int(i));
    b->setHorizontalAlignment(HorizontalAlignment::Fill);b->setVerticalAlignment(VerticalAlignment::Fill);
    b->accessibility()->setName(name);return b;
}
inline void paintButton(ImageButton* b,Icon iconId){
    b->setProperty("glyph",int(iconId));
    Container* cell=qobject_cast<Container*>(b->parent());
    if(cell && cell->count()>1){ImageView* image=qobject_cast<ImageView*>(cell->at(0));if(image)image->setImage(icon(iconId));}
}
inline void addButton(Container* cell,ImageButton* b,int size){
    ImageView* image=ImageView::create().image(icon(static_cast<Icon>(b->property("glyph").toInt())));
    width(image,size);height(image,size);image->setHorizontalAlignment(HorizontalAlignment::Center);image->setVerticalAlignment(VerticalAlignment::Center);
    image->setAccessibilityMode(A11yMode::Collapsed);cell->add(image);
    /* A transparent native button owns the whole action cell, including the icon margins. */
    cell->add(b);
}
inline Container* header(const QString& title, Label** out=0){
    Container* bar=Container::create().layout(DockLayout::create());height(bar,90);bar->setHorizontalAlignment(HorizontalAlignment::Fill);bar->setLeftPadding(18);bar->setBackground(Color::fromARGB(0xff262626));
    Label* caption=label(FontSize::Large);caption->setText(title);caption->setVerticalAlignment(VerticalAlignment::Center);bar->add(caption);if(out)*out=caption;return bar;
}
inline Container* footer(ImageButton* back,Container** middle){
    Container* bar=Container::create().layout(DockLayout::create());height(bar,90);bar->setHorizontalAlignment(HorizontalAlignment::Fill);bar->setBackground(Color::fromARGB(0xff262626));
    Container* left=Container::create().layout(DockLayout::create());width(left,108);left->setVerticalAlignment(VerticalAlignment::Fill);
    left->setHorizontalAlignment(HorizontalAlignment::Left);addButton(left,back,50);bar->add(left);
    Container* slash=Container::create();width(slash,2);height(slash,73);slash->setRotationZ(8);slash->setTranslationX(108);slash->setVerticalAlignment(VerticalAlignment::Center);slash->setBackground(Color::fromARGB(0xff1884ad));bar->add(slash);
    Container* actions=row();actions->setHorizontalAlignment(HorizontalAlignment::Center);actions->setVerticalAlignment(VerticalAlignment::Center);bar->add(actions);*middle=actions;return bar;
}
inline Container* slot(Container* bar,ImageButton* b){
    Container* cell=Container::create().layout(DockLayout::create());width(cell,162);height(cell,90);addButton(cell,b,62);bar->add(cell);return cell;
}
}
#endif
