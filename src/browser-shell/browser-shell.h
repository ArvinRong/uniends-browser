#ifndef BB10_BROWSER_SHELL_H
#define BB10_BROWSER_SHELL_H

#include <QtCore/QList>
#include <QtCore/QByteArray>
#include <QtCore/QObject>
#include <QtCore/QPointF>
#include <QtCore/QRect>
#include <QtCore/QVariant>
#include <QtCore/QSet>
#include <QtCore/QString>
#include <QtCore/QUrl>
#include <bb/cascades/Container>
#include "browser-shell-action-policy.h"
#include "browser-shell-icons.h"

namespace bb { class ImageData; }
namespace bb { namespace cascades {
class A11yComponentActivationEvent;
class ComponentA11ySpecialization;
class Container;
class Control;
class CustomA11yObject;
class ForeignWindowControl;
class ImageView;
class Label;
class LayoutUpdateHandler;
class Page;
class ProgressIndicator;
class DeviceShortcut;
class TrackpadEvent;
class TrackpadHandler;
class TapEvent;
class TapHandler;
class TextField;
} }

class BB10ShellAction : public bb::cascades::Container {
    Q_OBJECT
public:
    enum Presentation { MenuItem, TabItem, InlineAction };
    explicit BB10ShellAction(const QString& text, Presentation presentation=MenuItem,
                             ShellIcons::Icon graphic=ShellIcons::NoIcon);
    bool isValid() const { return m_valid; }
    void setText(const QString& text, const QString& detail=QString());
    void setEnabled(bool enabled);
    void setActive(bool active);
    void setThumbnail(const QByteArray& thumbnail);
    void setGraphic(ShellIcons::Icon graphic);
signals:
    void clicked();
private slots:
    void trackpadButton(bb::cascades::TrackpadEvent*);
    void tapped(bb::cascades::TapEvent*);
    void activate(bb::cascades::A11yComponentActivationEvent*);
private:
    bb::cascades::Label *m_icon, *m_title, *m_detail;
    bb::cascades::ImageView* m_thumbnail;
    bb::cascades::ImageView* m_graphic;
    bb::cascades::CustomA11yObject* m_accessibility;
    bool m_valid;
    bool m_pressed=false;
};

/* One open tab for the left menu's tab list. */
struct BB10TabInfo {
    QString title;
    QString address;
    bool active;
    BB10TabInfo():active(false) {}
};

struct BB10HomeTile {
    QString title;
    QUrl url;
    QByteArray thumbnail;
};

/* Native shell only. The host implements navigation, persistence, focus and
 * window visibility; no network or privileged system-browser data is used. */
class BB10BrowserShell : public QObject {
    Q_OBJECT
public:
    enum Capability {
        Navigate=BB10_SHELL_NAVIGATE, Back=BB10_SHELL_BACK, Forward=BB10_SHELL_FORWARD, Reload=BB10_SHELL_RELOAD,
        DesktopMode=BB10_SHELL_DESKTOP_MODE, Home=BB10_SHELL_HOME, Bookmarks=BB10_SHELL_BOOKMARKS, History=BB10_SHELL_HISTORY,
        PrivateBrowse=BB10_SHELL_PRIVATE_BROWSE, NewTab=BB10_SHELL_NEW_TAB, Settings=BB10_SHELL_SETTINGS,
        Downloads=BB10_SHELL_DOWNLOADS, SelectItems=BB10_SHELL_SELECT_ITEMS, Search=BB10_SHELL_SEARCH
    };
    explicit BB10BrowserShell(bb::cascades::ForeignWindowControl*,QObject* parent=0);
    bool isValid() const { return m_valid; }
    bb::cascades::Page* page() const { return m_page; }
    bb::cascades::TextField* addressField() const { return m_address; }
    bb::cascades::Container* pageBody() const { return m_body; }
    /* Place a bookmarks/history panel root over the page area (once). */
    void setLibraryPanel(bb::cascades::Container* panel);
    bool libraryVisible() const { return m_libraryVisible; }
    bool homeVisible() const { return m_homeVisible; }
    /* A left or right menu covers the page: the host must stop delivering
     * input to the web view while it is open. */
    void focusToolbarFromWeb(double fraction);
    bool toolbarFocused() const;
    bool menuOpen() const { return m_menu!=0; }
    bool desktopMode() const { return m_desktop; }

    /* Only set a capability once the host connected and can perform it. Back
     * and Forward should reflect the current page's actual navigation state. */
    void setCapabilities(unsigned capabilities);
    void setHomeTiles(const QList<BB10HomeTile>& tiles);
    bool hasHomeTile(const QUrl& url) const;
    void setHomeThumbnail(const QUrl& url,const QByteArray& thumbnail);
    void collapseAddressBar();
    /* Tabs shown in the left menu, in order (at most MaxTabs). Empty title
     * and address mean a new tab. The host owns the tab state. */
    enum { MaxTabs=8 };
    void setTabs(const QList<BB10TabInfo>& tabs);
    /* Avoid overwriting text the user is actively editing; returns false if
     * the address has focus. The host may retry on focus loss. */
    bool setAddressText(const QString& text);
    void setErrorMessage(const QString& text);
    /* Lets the host clear only the notice it posted, never a newer message. */
    QString errorMessage() const;
    void setLoading(bool loading);
    void showInitialLoad(const QString& host);
    void hideInitialLoad();
    bool initialLoadVisible() const;
    /* Estimated progress 0..1 of the current load; shown while loading. */
    void setLoadProgress(double progress);
    /* Host calls these only after the engine has accepted the change. */
    void setHomeVisible(bool visible);
    void setDesktopMode(bool desktop);
    bool incognito() const { return m_incognito; }
    void setIncognito(bool enabled);
    void setPageZoomPercent(int percent);
    void setPageZoomAvailable(bool available);
    void showPinchPreview(const bb::ImageData&, const QPointF& anchor, unsigned background);
    void setPinchPreviewBacking(const bb::ImageData&, const QRect&, const QPointF& anchor);
    double pinchPreviewFactor(double requested) const;
    void scalePinchPreview(double factor);
    void hidePinchPreview();
    /* May be called on an outside tap; focus restoration is host-owned. */
    void dismissMenus(bool restoreFocus=true);

signals:
    void navigateRequested(const QString& text);
    void backRequested();
    void forwardRequested();
    void reloadRequested();
    void desktopModeRequested(bool desktop);
    void homeRequested();
    void bookmarksRequested();
    /* Save the page being shown; only emitted while a page is visible. */
    void addBookmarkRequested();
    void historyRequested();
    void privateBrowseRequested();
    void incognitoChanged(bool enabled);
    void newTabRequested();
    /* Index into the list last given to setTabs(). */
    void tabSelected(int index);
    void tabCloseRequested(int index);
    void settingsRequested();
    void downloadsRequested();
    void selectItemsRequested();
    void homeThumbnailChanged(QUrl url,QByteArray thumbnail);
    void removeHomeRecordsRequested(QVariantList records);
    /* The host must synchronize WPE Screen visibility and restore actual
     * web focus; Cascades setVisible alone is not proof of either. */
    void webVisibilityRequested(bool visible);
    void restoreWebFocusRequested();
    /* A menu started covering the page (true) or stopped (false). */
    void menuChanged(bool open);
    void libraryBackRequested();
    /* The user asked to stop the current load. */
    void stopRequested();
    void pageZoomRequested(int action);

public slots:
    /* Re-read all texts after the UI language changed. */
    void retranslate();
    void setRecentVisits(const QVariantList& visits);
    void setLibraryVisible(bool visible);
    void returnToLibraryDrawer(bool history);
private slots:
    void focusOpenDrawer();
    void deviceBack();
    void updateToolbarHighlight();
    void editTrackpad(bb::cascades::TrackpadEvent*);
    void trackpadItem(bb::cascades::TrackpadEvent*);
    void submitAddress();
    void expandAddressBar();
    void activateCompactAddress(bb::cascades::A11yComponentActivationEvent* event);
    void goClicked();
    void activateTile();
    void activateAccessibleTile(bb::cascades::A11yComponentActivationEvent* event);
    void toggleLeftMenu();
    void toggleRightMenu();
    void dismissMenuFromPage();
    void alignRightMenu();
    void requestBack();
    void requestForward();
    void requestReload();
    void requestDesktop();
    void showPageZoom();
    void decreasePageZoom();
    void resetPageZoom();
    void increasePageZoom();
    void requestHome();
    void requestBookmarks();
    void requestAddBookmark();
    void requestHistory();
    void requestPrivate();
    void requestNewTab();
    void tabOpenClicked();
    void tabCloseClicked();
    void requestSettings();
    void requestDownloads();
    void requestSelectItems();
    void cancelHomeSelection();
    void deleteHomeSelection();
    void addressFocusChanged(bool focused);
    void addressTextChanging(const QString& text);
    void webFocusChanged(bool focused);

private:
    bool can(Capability capability) const { return bb10_shell_action_available(m_capabilities,m_homeVisible,capability)!=0; }
    void refresh();
    void closeMenus(bool restoreFocus);
    void setMenu(int menu);
    void activateTileIndex(int index);
    void updateAddressBar();
    void updateHomeTileImage(int index);
    void refreshHomeThumbnailImages();
    void updateTabRow(int index);
    void updateTabThumbnail(int index);
    bool m_valid,m_homeVisible,m_desktop,m_lastAddressFocus,m_menuReturnAddress;
    bool m_incognito=false;
    bb::cascades::Container* m_homeRows[3];
    bb::cascades::Label* m_incognitoHome=0;
    int m_menu;
    unsigned m_capabilities;
    bb::cascades::Page* m_page;
    bb::cascades::ForeignWindowControl* m_view;
    bb::cascades::TextField* m_address;
    bb::cascades::Label* m_error;
    bb::cascades::ProgressIndicator* m_progress;
    bb::cascades::Container *m_addressWell=0,*m_addressSurface=0;
    BB10ShellAction* m_returnItem=0;
    bb::cascades::TrackpadHandler* m_addressPad=0;
    bb::cascades::TrackpadHandler* m_tilePads[9];
    QObject* m_pressedItem=0;
    bb::cascades::Container *m_toolbar=0,*m_compactBar=0,*m_backDivider=0,*m_goDivider=0;
    bb::cascades::Container* m_menuShade=0;
    bb::cascades::Container* m_rightMenuSpacer=0;
    bb::cascades::LayoutUpdateHandler *m_drawerFrame=0,*m_actionFrame=0;
    bb::cascades::Label* m_compactAddress=0;
    bb::cascades::CustomA11yObject* m_compactAccessibility=0;
    QString m_currentAddress;
    bool m_addressExpanded=false;
    bool m_pageZoomAvailable=false;
    bool m_loadingNow=false;
    bool m_addressEdited=false;
    bool m_addressEditing=false;
    bb::cascades::DeviceShortcut *m_backShortcut=0;
    bb::cascades::Container *m_tabsDivider=0,*m_moreDivider=0;
    void updateGoButton();
    bb::cascades::Container *m_home,*m_left,*m_right,*m_body;
    bb::cascades::Container* m_initialLoad=0;
    bb::cascades::Label* m_initialHost=0;
    bb::cascades::Container* m_pinchLayer=0;
    bb::cascades::ImageView* m_pinchImage=0;
    bb::cascades::ImageView* m_pinchBacking=0;
    bool m_pinchBackingAvailable=false;
    BB10ShellAction *m_go,*m_back,*m_tabsButton=0,*m_moreButton=0;
    BB10ShellAction *m_forward,*m_reload,*m_mode,*m_homeAction,*m_bookmarks,*m_history,
        *m_private,*m_newTab,*m_settings,*m_downloads,*m_selectItems,*m_addBookmark,*m_zoomAction=0;
    BB10ShellAction *m_zoomMinus=0,*m_zoomReset=0,*m_zoomPlus=0;
    bb::cascades::Container* m_zoomControls=0;
    bb::cascades::Container* m_tiles[9];
    bb::cascades::Label* m_tileLabels[9];
    bb::cascades::Label* m_tileHosts[9];
    bb::cascades::Container* m_tileCaptions[9];
    bb::cascades::ImageView* m_tileImages[9];
    unsigned m_dirtyHomeThumbnails=0;
    bool m_libraryVisible=false,m_selectingHome=false;
    QVariantList m_recentVisits;
    QSet<qint64> m_selectedVisits;
    bb::cascades::Container* m_homeSelectionBar=0;
    BB10ShellAction *m_cancelHome=0,*m_deleteHome=0;
    bb::cascades::TapHandler* m_tileTaps[9];
    bb::cascades::CustomA11yObject* m_tileAccessibility[9];
    bb::cascades::ComponentA11ySpecialization* m_tileActions[9];
    QList<BB10HomeTile> m_entries;
    QList<BB10TabInfo> m_tabInfo;
    bb::cascades::Container* m_tabRows[MaxTabs];
    BB10ShellAction* m_tabOpen[MaxTabs];
    BB10ShellAction* m_tabClose[MaxTabs];
};
#endif
