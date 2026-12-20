#ifndef BB10_BROWSER_SCRIPT_DIALOG_H
#define BB10_BROWSER_SCRIPT_DIALOG_H

#include <QtCore/QObject>
#include <QtCore/QString>
#include <bb/system/SystemUiResult>

namespace bb { namespace system { class SystemDialog; class SystemPrompt; } }

/* Shows JavaScript alert/confirm/prompt/beforeunload requests as BB10 system
 * dialogs. It holds no engine state: the host polls the engine after each
 * iteration and passes the current request to sync(); a request with serial
 * 0 means none is pending, and a shown dialog for an older serial is
 * cancelled. Answers are reported through answered() with the serial they
 * belong to; the host must give that serial back to the engine, which
 * rejects stale ones. Use on the Cascades UI thread only. */
struct BB10ScriptDialogRequest {
    unsigned serial;
    int type;            /* BB10_SCRIPT_DIALOG_* from bb10-script-dialog.h */
    QString message;
    QString defaultText; /* prompt only */
    bool offerSuppress;
    BB10ScriptDialogRequest():serial(0),type(0),offerSuppress(false) {}
};

class BB10ScriptDialogPresenter : public QObject {
    Q_OBJECT
public:
    explicit BB10ScriptDialogPresenter(QObject* parent=0);
    ~BB10ScriptDialogPresenter();
    void sync(const BB10ScriptDialogRequest& pending);
    bool active() const { return m_serial!=0; }
    unsigned serial() const { return m_serial; }
signals:
    /* accepted: OK / leave page. text: prompt entry when accepted. */
    void answered(unsigned serial,bool accepted,const QString& text,bool suppress);
    /* A dialog was shown (true) or closed for any reason (false). */
    void activeChanged(bool active);
private slots:
    void dialogFinished(bb::system::SystemUiResult::Type result);
    void promptFinished(bb::system::SystemUiResult::Type result);
private:
    void show(const BB10ScriptDialogRequest& request);
    void dismiss();
    unsigned m_serial;
    bb::system::SystemDialog* m_dialog;
    bb::system::SystemPrompt* m_prompt;
};

#endif
