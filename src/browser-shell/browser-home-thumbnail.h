#ifndef BB10_BROWSER_HOME_THUMBNAIL_H
#define BB10_BROWSER_HOME_THUMBNAIL_H
#include <QtCore/QCryptographicHash>
#include <QtCore/QUrl>

inline QByteArray homeThumbnailKey(QUrl url)
{
    url.setFragment(QString());
    if(url.path().isEmpty())url.setPath(QLatin1String("/"));
    return QByteArray("document/")+QCryptographicHash::hash(url.toEncoded(),QCryptographicHash::Sha1).toHex();
}
#endif
