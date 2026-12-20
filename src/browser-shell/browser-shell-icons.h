#ifndef BB10_BROWSER_SHELL_ICONS_H
#define BB10_BROWSER_SHELL_ICONS_H

#include <bb/ImageData>
#include <bb/cascades/Image>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <cmath>
#include <cstring>

namespace ShellIcons {
enum Icon { NoIcon, Tabs, More, Bookmarks, History, Private, NewTab, Home,
            AddBookmark, Forward, Reload, Desktop, Zoom, Settings, Downloads, SelectItems,
            EditSelect, EditCopy, EditCut, EditPaste, EditAll };

inline bb::cascades::Image image(Icon icon)
{
    // One transparent 64px tile per control. The toolbar and drawers use the
    // same pixel grid on the Q10; the visible silhouette varies by action.
    QImage pixels(64,64,QImage::Format_ARGB32_Premultiplied);
    pixels.fill(0);
    QPainter p(&pixels);
    p.setRenderHint(QPainter::Antialiasing);
    const QColor ink(238,238,238);
    const QPen line(ink,icon==Tabs?3.5:4,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin);
    p.setPen(line);
    QPainterPath shape;
    switch(icon){
    case EditSelect:
        p.drawLine(22,10,22,50);p.drawLine(15,10,29,10);
        p.drawLine(15,50,29,50);
        p.setBrush(ink);p.drawRect(QRectF(29,18,19,24));
        p.drawLine(50,17,50,48);p.drawEllipse(QPointF(50,53),4,4);break;
    case EditCopy:
        p.drawRoundedRect(QRectF(22,18,31,38),2,2);
        shape.moveTo(14,44);shape.lineTo(10,44);shape.lineTo(10,7);
        shape.lineTo(41,7);shape.lineTo(41,11);p.drawPath(shape);
        p.drawLine(30,29,45,29);p.drawLine(30,38,43,38);break;
    case EditCut:
        p.drawEllipse(QPointF(16,47),8,8);p.drawEllipse(QPointF(48,47),8,8);
        p.drawLine(22,41,51,9);p.drawLine(42,41,13,9);break;
    case EditPaste:
        shape.moveTo(20,13);shape.lineTo(11,13);shape.lineTo(11,56);
        shape.lineTo(53,56);shape.lineTo(53,13);shape.lineTo(44,13);p.drawPath(shape);
        p.drawRoundedRect(QRectF(22,7,20,12),3,3);
        p.drawLine(21,30,43,30);p.drawLine(21,40,37,40);break;
    case EditAll:
        p.setPen(QPen(ink,3,Qt::DashLine));
        p.drawRect(QRectF(7,10,50,44));p.setPen(line);
        for(int y=22;y<49;y+=10)p.drawLine(17,y,47,y);
        break;
    case Tabs:
    case NewTab:
    case SelectItems: {
        const bool large=icon!=Tabs;
        const int left=large?7:10,top=large?17:18,side=large?39:35;
        shape.moveTo(left+14,top-5);shape.lineTo(left+14,top-9);
        shape.lineTo(left+side+9,top-9);shape.lineTo(left+side+9,top+side-12);
        shape.lineTo(left+side+6,top+side-12);
        p.drawPath(shape);
        if(icon==SelectItems)p.setBrush(ink);
        p.drawRoundedRect(QRectF(left,top,side,side),1.5,1.5);
        if(icon==SelectItems){
            p.setCompositionMode(QPainter::CompositionMode_Clear);
            p.setBrush(Qt::NoBrush);
            QPainterPath tick;tick.moveTo(17,37);tick.lineTo(24,44);tick.lineTo(39,29);
            p.drawPath(tick);
        }else if(icon==NewTab){
            p.drawLine(45,48,62,48);p.drawLine(54,39,54,57);
        }
        break;
    }
    case More:
        p.setPen(Qt::NoPen);p.setBrush(Qt::white);
        for(int cy=18;cy<=46;cy+=14)p.drawEllipse(QPointF(32,cy),3,3);
        break;
    case Bookmarks:
    case AddBookmark: {
        QPolygonF star;
        for(int i=0;i<10;++i){
            const double a=(i*36-90)*3.141592653589793/180;
            const int radius=(i%2)?12:26;
            star<<QPointF(32+radius*std::cos(a),31+radius*std::sin(a));
        }
        if(icon==Bookmarks)p.setBrush(ink);
        p.drawPolygon(star);
        if(icon==AddBookmark){p.drawLine(42,52,59,52);p.drawLine(51,43,51,60);}
        break;
    }
    case History:
        p.drawArc(QRectF(9,9,45,45),150*16,-328*16);
        shape.moveTo(7,13);shape.lineTo(8,23);shape.lineTo(18,21);p.drawPath(shape);
        p.drawLine(32,18,32,32);p.drawLine(32,32,44,32);
        break;
    case Private:
        p.drawLine(4,24,60,24);
        p.drawRoundedRect(QRectF(6,24,21,17),7,7);
        p.drawRoundedRect(QRectF(37,24,21,17),7,7);
        p.drawLine(27,28,37,28);
        break;
    case Home:
        shape.moveTo(6,30);shape.lineTo(32,8);shape.lineTo(58,30);
        shape.moveTo(13,26);shape.lineTo(13,54);shape.lineTo(26,54);shape.lineTo(26,38);
        shape.lineTo(38,38);shape.lineTo(38,54);shape.lineTo(51,54);shape.lineTo(51,26);
        p.drawPath(shape);break;
    case Forward:
        p.setPen(QPen(ink,9,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        shape.moveTo(22,11);shape.lineTo(44,32);shape.lineTo(22,53);p.drawPath(shape);break;
    case Reload:
        p.drawArc(QRectF(9,9,46,46),26*16,307*16);
        shape.moveTo(53,9);shape.lineTo(54,24);shape.lineTo(40,23);p.drawPath(shape);break;
    case Desktop:
        p.drawRoundedRect(QRectF(5,10,54,37),2,2);p.drawLine(32,48,32,55);
        p.drawLine(19,55,45,55);break;
    case Zoom:
        p.drawEllipse(QRectF(7,6,37,37));p.drawLine(39,39,56,56);
        p.drawLine(15,24,35,24);p.drawLine(25,14,25,34);break;
    case Settings: {
        QPolygonF gear;
        const int radii[]={19,26,26,19};
        for(int i=0;i<8;++i)for(int j=0;j<4;++j){
            const double a=(i*45+j*9-13.5)*3.141592653589793/180;
            gear<<QPointF(32+radii[j]*std::cos(a),32+radii[j]*std::sin(a));
        }
        shape.addPolygon(gear);shape.closeSubpath();shape.addEllipse(QPointF(32,32),11,11);
        p.setPen(Qt::NoPen);p.fillPath(shape,ink);break;
    }
    case Downloads:
        shape.moveTo(52,42);shape.lineTo(52,53);shape.lineTo(5,53);
        shape.lineTo(5,15);shape.lineTo(21,15);shape.lineTo(26,20);shape.lineTo(32,20);
        p.drawPath(shape);
        p.setPen(QPen(ink,5,Qt::SolidLine,Qt::SquareCap,Qt::MiterJoin));
        p.drawLine(59,13,40,32);shape=QPainterPath();
        shape.moveTo(40,16);shape.lineTo(40,33);shape.lineTo(57,33);p.drawPath(shape);break;
    case NoIcon: break;
    }
    p.end();
    const QImage rgba=pixels.rgbSwapped();
    bb::ImageData data(bb::PixelFormat::RGBA_Premultiplied,64,64);
    for(int y=0;y<64;++y)std::memcpy(data.pixels()+y*data.bytesPerLine(),rgba.constScanLine(y),64*4);
    return bb::cascades::Image(data);
}
}
#endif
