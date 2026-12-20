#ifndef BB10_BROWSER_I18N_H
#define BB10_BROWSER_I18N_H

#include <QtCore/QObject>
#include <QtCore/QString>

class QTranslator;
namespace bb { namespace cascades { class LocaleHandler; } }

/* UI language for the browser. Source strings are English; a Qt translation
 * (bb10browser_<lang>.qm) is installed when the system language has one.
 * Currently: zh_CN (Mandarin, Simplified Chinese). Any other "zh" locale
 * also uses zh_CN until a Traditional Chinese translation exists; all other
 * languages use the English source strings.
 *
 * Create after the Cascades Application. languageChanged() is emitted after
 * the translator was replaced following a system language change; existing
 * controls must then re-read their texts (BB10BrowserShell::retranslate()).
 * Dialogs created later pick up the new language automatically. */
class BB10BrowserTranslations : public QObject {
    Q_OBJECT
public:
    explicit BB10BrowserTranslations(const QString& directory,QObject* parent=0);
    ~BB10BrowserTranslations();
    /* Language actually loaded: e.g. "zh_CN", or "en" for the source strings. */
    QString language() const { return m_language; }
    /* Pure mapping from a QLocale name (e.g. "zh_TW", "en_GB") to the
     * translation to load; empty means English source strings. */
    static QString translationFor(const QString& localeName);
signals:
    void languageChanged();
private slots:
    void systemLanguageChanged();
private:
    void load();
    QString m_directory;
    QString m_language;
    QTranslator* m_translator;
    bb::cascades::LocaleHandler* m_locale;
};

#endif
