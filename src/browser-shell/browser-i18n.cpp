#include "browser-i18n.h"
#include <bb/cascades/LocaleHandler>
#include <QtCore/QCoreApplication>
#include <QtCore/QLocale>
#include <QtCore/QTranslator>
#include <stdio.h>

BB10BrowserTranslations::BB10BrowserTranslations(const QString& directory,QObject* parent)
    :QObject(parent),m_directory(directory),m_translator(0),m_locale(new bb::cascades::LocaleHandler(this))
{
    if(!connect(m_locale,SIGNAL(systemLanguageChanged()),this,SLOT(systemLanguageChanged())))
        puts("FAIL language change signal connection");
    load();
}

BB10BrowserTranslations::~BB10BrowserTranslations()
{
    if(m_translator)QCoreApplication::removeTranslator(m_translator);
}

QString BB10BrowserTranslations::translationFor(const QString& localeName)
{
    if(localeName==QLatin1String("zh") || localeName.startsWith(QLatin1String("zh_")))return QString::fromLatin1("zh_CN");
    return QString();
}

void BB10BrowserTranslations::load()
{
    if(m_translator){QCoreApplication::removeTranslator(m_translator);delete m_translator;m_translator=0;}
    QString system=QLocale().name();
    QString wanted=translationFor(system);
    m_language=QString::fromLatin1("en");
    if(!wanted.isEmpty()){
        QTranslator* translator=new QTranslator(this);
        if(translator->load(QString::fromLatin1("bb10browser_")+wanted,m_directory) && !translator->isEmpty()){
            QCoreApplication::installTranslator(translator); /* void in Qt 4 */
            m_translator=translator;m_language=wanted;
        } else {
            /* Missing or unreadable file: fall back to English, visibly. */
            printf("I18N translation %s not loaded from %s\n",wanted.toLatin1().constData(),m_directory.toLocal8Bit().constData());
            delete translator;
        }
    }
    printf("I18N system=%s language=%s\n",system.toLatin1().constData(),m_language.toLatin1().constData());
}

void BB10BrowserTranslations::systemLanguageChanged()
{
    /* As in the LocaleHandler documentation, a default-constructed QLocale
     * reflects the new system language when this signal arrives. */
    load();
    emit languageChanged();
}
