#ifndef BB10_BOOKMARK_TAGS_H
#define BB10_BOOKMARK_TAGS_H
#include <QtCore/QCryptographicHash>
#include <QtCore/QDir>
#include <QtCore/QSettings>
inline QString bookmarkPreferences(){return QDir::home().filePath("bb10-browser/bookmarks.ini");}
inline QString bookmarkTagKey(const QString& url){return "tag/"+QString::fromLatin1(QCryptographicHash::hash(url.toUtf8(),QCryptographicHash::Sha1).toHex());}
#endif
