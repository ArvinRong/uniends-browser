#ifndef BB10_BROWSER_LIBRARY_PANEL_H
#define BB10_BROWSER_LIBRARY_PANEL_H
#include <QtCore/QList>
#include <bb/system/SystemUiResult>
#include <QtCore/QVariant>
#include <QtCore/QSet>
#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtCore/QtGlobal>

namespace bb { namespace cascades { class Button; class ImageButton; class SegmentedControl; class Container; class Label; class TextField; class ListView; class ArrayDataModel; } }

struct BB10LibraryPanelEntry { QString title; QString address; };

/* Standalone UI only. Host retains the data model, confirmation and action
 * ownership; it must manage WPE visibility/focus when presenting this root. */
class BB10LibraryPanel : public QObject {
    Q_OBJECT
public:
    enum Kind { Bookmarks=1, History=2, PageSize=5 };
    explicit BB10LibraryPanel(quint64 lifetime, QObject *parent=0);
    bool isValid() const;
    bb::cascades::Container *root() const;
    /* Ticket and loading revision come from model info(); ticket must
     * increase within this panel. */
    bool showLoading(quint64 ticket, quint64 revision, Kind kind);
    /* revision comes from panel_info(); it must increase for every accepted
     * render. Entries and display strings are copied; no URL is acted on. */
    bool showPage(quint64 ticket, quint64 revision, int page, bool previous, bool next,
                  const QList<BB10LibraryPanelEntry> &entries);
    bool showError(quint64 ticket, quint64 revision, const QString &message);
    bool showRecords(quint64 ticket, quint64 revision, const QVariantList& entries);

    void hidePanel();
signals:
    void openRequested(quint64 lifetime, quint64 ticket, quint64 revision, int visibleRow);
    void removeRequested(quint64 lifetime, quint64 ticket, quint64 revision, int visibleRow);
    void deleteRecordsRequested(QVariantList records);
    void pageRequested(quint64 lifetime, quint64 ticket, quint64 revision, int direction);
    void closeRequested(quint64 lifetime, quint64 ticket, quint64 revision);
public slots:
    void startSelection();
private slots:
    void rowTriggered(QVariantList path);
    void filterChanged();
    void toggleSearch();
    void toggleLayout();
    void changeSegment(int);
    void trashClicked();
    void selectItem();
    void editTag();
    void tagFinished(bb::system::SystemUiResult::Type);
    void deleteSelection();
    void cancelSelection();
    void previousPage();
    void nextPage();
    void closeClicked();
private:
    void clearRows();
    bool accepts(quint64 ticket, quint64 revision) const;
    QPointer<bb::cascades::Container> m_root;
    void rebuildList();
    void updateActions();
    bb::cascades::Label *m_heading, *m_status;
    bb::cascades::TextField *m_filter;
    bb::cascades::ListView *m_list;
    bb::cascades::ArrayDataModel *m_data;
    bb::cascades::Button *m_previous, *m_next, *m_fixtureSelect;
    bb::cascades::Container *m_header,*m_segmentsBar,*m_searchCell,*m_layoutCell,*m_trashCell;
    bb::cascades::ImageButton *m_back,*m_search,*m_layout,*m_trash;
    bb::cascades::SegmentedControl *m_segments;
    bool m_grid,m_gridApplied,m_searching;
    QString m_groupTitle;
    QVariantList m_entries;
    QSet<int> m_selected;
    QString m_day;
    Kind m_kind;
    bool m_selecting, m_fixturePage;
    quint64 m_lifetime, m_lastTicket, m_ticket, m_revision;
    int m_rows;
    bool m_valid, m_active, m_interactive;
};
#endif
