#ifndef BB10_BROWSER_OPTION_MENU_H
#define BB10_BROWSER_OPTION_MENU_H

#include <QtCore/QList>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QVariant>

namespace bb { namespace cascades { class Dialog; class ListView; class ArrayDataModel; } }

/* Shows a web page's <select> popup as a full-screen Cascades list. It holds
 * no engine state: the host polls the engine and passes the pending popup to
 * sync(); serial 0 means none, and a list shown for an older serial is closed
 * silently. Row i of the list is item i of the engine's popup (group labels
 * become headers), so a chosen row is reported as that item index; the
 * engine validates it. The list opens scrolled to the current option, which
 * is marked with a checkmark; one tap chooses. Cascades UI thread only.
 *
 * (A system SystemListDialog was tried first: with dismiss-on-selection it
 * reported a preselected row as the user's choice and closed, and it cannot
 * scroll to a row without preselecting it.) */
struct BB10OptionMenuItem {
    QString label;
    bool enabled;
    bool groupLabel;
    bool groupChild;
    bool selected;
    BB10OptionMenuItem():enabled(true),groupLabel(false),groupChild(false),selected(false) {}
};
struct BB10OptionMenuRequest {
    unsigned serial;
    QList<BB10OptionMenuItem> items;
    BB10OptionMenuRequest():serial(0) {}
};

class BB10OptionMenuPresenter : public QObject {
    Q_OBJECT
public:
    explicit BB10OptionMenuPresenter(QObject* parent=0);
    ~BB10OptionMenuPresenter();
    void sync(const BB10OptionMenuRequest& pending);
    bool active() const { return m_serial!=0; }
    unsigned serial() const { return m_serial; }
signals:
    /* index: chosen item, or -1 when the user cancelled. */
    void chosen(unsigned serial,int index);
    void activeChanged(bool active);
private slots:
    void rowTriggered(QVariantList indexPath);
    void cancelClicked();
    void listOpened();
private:
    void dismiss();
    void finish(int index);
    unsigned m_serial;
    int m_current;
    bb::cascades::Dialog* m_dialog;
    bb::cascades::ListView* m_listView;
    bb::cascades::ArrayDataModel* m_model;
};

#endif
