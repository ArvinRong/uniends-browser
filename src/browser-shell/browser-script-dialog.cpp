#include "browser-script-dialog.h"
#include "../bb10-script-dialog.h"
#include <bb/system/SystemDialog>
#include <bb/system/SystemPrompt>
#include <bb/system/SystemUiButton>
#include <bb/system/SystemUiInputField>
#include <QtCore/QCoreApplication>

using namespace bb::system;

/* English source strings; the zh_CN translation follows the wording of the
 * BB10 10.3.3 stock browser. */
static QString text(const char* source) { return QCoreApplication::translate("BB10ScriptDialogPresenter",source); }
/* Keep a hostile page from building an unbounded system dialog. */
static const int kMaxMessage=4000;

BB10ScriptDialogPresenter::BB10ScriptDialogPresenter(QObject* parent)
    :QObject(parent),m_serial(0),m_dialog(0),m_prompt(0) {}

BB10ScriptDialogPresenter::~BB10ScriptDialogPresenter()
{
    /* The engine owns the request; it abandons it when the view goes away. */
    if(m_dialog){m_dialog->disconnect(this);m_dialog->cancel();}
    if(m_prompt){m_prompt->disconnect(this);m_prompt->cancel();}
}

void BB10ScriptDialogPresenter::sync(const BB10ScriptDialogRequest& pending)
{
    if(pending.serial==m_serial)return;
    if(m_serial)dismiss();
    if(pending.serial)show(pending);
}

void BB10ScriptDialogPresenter::dismiss()
{
    /* The engine no longer waits for this serial (abandoned or replaced):
     * close without reporting an answer. */
    if(m_dialog){m_dialog->disconnect(this);m_dialog->cancel();m_dialog->deleteLater();m_dialog=0;}
    if(m_prompt){m_prompt->disconnect(this);m_prompt->cancel();m_prompt->deleteLater();m_prompt=0;}
    m_serial=0;
    emit activeChanged(false);
}

void BB10ScriptDialogPresenter::show(const BB10ScriptDialogRequest& request)
{
    QString message=request.message.left(kMaxMessage);
    if(request.type==BB10_SCRIPT_DIALOG_PROMPT){
        SystemPrompt* prompt=new SystemPrompt(this);
        prompt->setTitle(text(QT_TRANSLATE_NOOP("BB10ScriptDialogPresenter","JavaScript Prompt")));
        prompt->setBody(message);
        prompt->inputField()->setDefaultText(request.defaultText);
        prompt->confirmButton()->setLabel(text(QT_TRANSLATE_NOOP("BB10ScriptDialogPresenter","OK")));
        prompt->cancelButton()->setLabel(text(QT_TRANSLATE_NOOP("BB10ScriptDialogPresenter","Cancel")));
        if(request.offerSuppress){prompt->setIncludeRememberMe(true);prompt->setRememberMeText(text(QT_TRANSLATE_NOOP("BB10ScriptDialogPresenter","Suppress further dialogs?")));prompt->setRememberMeChecked(false);}
        if(!connect(prompt,SIGNAL(finished(bb::system::SystemUiResult::Type)),this,SLOT(promptFinished(bb::system::SystemUiResult::Type)))){
            delete prompt;return; /* engine keeps waiting; host can retry */
        }
        m_prompt=prompt;
    } else {
        SystemDialog* dialog=new SystemDialog(this);
        switch(request.type){
        case BB10_SCRIPT_DIALOG_ALERT:
            dialog->setTitle(text(QT_TRANSLATE_NOOP("BB10ScriptDialogPresenter","JavaScript Alert")));dialog->setBody(message);
            dialog->confirmButton()->setLabel(text(QT_TRANSLATE_NOOP("BB10ScriptDialogPresenter","OK")));
            dialog->cancelButton()->setLabel(QString()); /* unlabeled buttons are not shown */
            break;
        case BB10_SCRIPT_DIALOG_CONFIRM:
            dialog->setTitle(text(QT_TRANSLATE_NOOP("BB10ScriptDialogPresenter","JavaScript Confirm")));dialog->setBody(message);
            dialog->confirmButton()->setLabel(text(QT_TRANSLATE_NOOP("BB10ScriptDialogPresenter","OK")));dialog->cancelButton()->setLabel(text(QT_TRANSLATE_NOOP("BB10ScriptDialogPresenter","Cancel")));
            break;
        case BB10_SCRIPT_DIALOG_BEFORE_UNLOAD:
            dialog->setTitle(text(QT_TRANSLATE_NOOP("BB10ScriptDialogPresenter","Confirm Navigation")));
            dialog->setBody(message.isEmpty() ? text(QT_TRANSLATE_NOOP("BB10ScriptDialogPresenter","Are you sure you want to leave this page?")) : message+QString::fromLatin1("\n\n")+text(QT_TRANSLATE_NOOP("BB10ScriptDialogPresenter","Are you sure you want to leave this page?")));
            dialog->confirmButton()->setLabel(text(QT_TRANSLATE_NOOP("BB10ScriptDialogPresenter","Leave Page")));dialog->cancelButton()->setLabel(text(QT_TRANSLATE_NOOP("BB10ScriptDialogPresenter","Stay on Page")));
            break;
        default:
            delete dialog;return;
        }
        if(request.offerSuppress){dialog->setIncludeRememberMe(true);dialog->setRememberMeText(text(QT_TRANSLATE_NOOP("BB10ScriptDialogPresenter","Suppress further dialogs?")));dialog->setRememberMeChecked(false);}
        if(!connect(dialog,SIGNAL(finished(bb::system::SystemUiResult::Type)),this,SLOT(dialogFinished(bb::system::SystemUiResult::Type)))){
            delete dialog;return;
        }
        m_dialog=dialog;
    }
    m_serial=request.serial;
    emit activeChanged(true);
    if(m_prompt)m_prompt->show();else m_dialog->show();
}

void BB10ScriptDialogPresenter::dialogFinished(SystemUiResult::Type result)
{
    if(!m_dialog || sender()!=m_dialog)return;
    SystemDialog* dialog=m_dialog;m_dialog=0;
    unsigned serial=m_serial;m_serial=0;
    bool accepted=result==SystemUiResult::ConfirmButtonSelection;
    bool suppress=dialog->includeRememberMe() && dialog->rememberMeSelection();
    dialog->deleteLater();
    emit answered(serial,accepted,QString(),suppress);
    emit activeChanged(false);
}

void BB10ScriptDialogPresenter::promptFinished(SystemUiResult::Type result)
{
    if(!m_prompt || sender()!=m_prompt)return;
    SystemPrompt* prompt=m_prompt;m_prompt=0;
    unsigned serial=m_serial;m_serial=0;
    bool accepted=result==SystemUiResult::ConfirmButtonSelection;
    QString entry=accepted ? prompt->inputFieldTextEntry() : QString();
    bool suppress=prompt->includeRememberMe() && prompt->rememberMeSelection();
    prompt->deleteLater();
    emit answered(serial,accepted,entry,suppress);
    emit activeChanged(false);
}
