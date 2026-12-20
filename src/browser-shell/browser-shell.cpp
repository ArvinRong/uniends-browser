#include "browser-shell.h"
#include <bb/ImageData>
#include <bb/cascades/AbsoluteLayout>
#include <bb/cascades/AbsoluteLayoutProperties>
#include <bb/cascades/A11yComponentActivationEvent>
#include <bb/cascades/A11yComponentActivationType>
#include <bb/cascades/A11yMode>
#include <bb/cascades/A11yRole>
#include <bb/cascades/A11yStateHolder>
#include <bb/cascades/Color>
#include <bb/cascades/ComponentA11ySpecialization>
#include <bb/cascades/Container>
#include <bb/cascades/CustomA11yObject>
#include <bb/cascades/DockLayout>
#include <bb/cascades/DeviceShortcut>
#include <bb/cascades/FocusPolicy>
#include <bb/cascades/ContainerNavigation>
#include <bb/cascades/ChildrenNavigationBehavior>
#include <bb/cascades/NavigationFocusPolicy>
#include <bb/cascades/TrackpadEvent>
#include <bb/cascades/TrackpadHandler>
#include <QtCore/QTimer>
#include <bb/cascades/ForeignWindowControl>
#include <bb/cascades/HorizontalAlignment>
#include <bb/cascades/Image>
#include <bb/cascades/ImageView>
#include <bb/cascades/LayoutOrientation>
#include <bb/cascades/LayoutUpdateHandler>
#include <bb/cascades/Label>
#include <bb/cascades/Page>
#include <bb/cascades/ProgressIndicator>
#include <bb/cascades/ScrollView>
#include <bb/cascades/ScalingMethod>
#include <bb/cascades/StackLayout>
#include <bb/cascades/StackLayoutProperties>
#include <bb/cascades/TapHandler>
#include <bb/cascades/TapEvent>
#include <bb/cascades/TextField>
#include <bb/cascades/TextFieldInputMode>
#include <bb/cascades/TextFormat>
#include <bb/cascades/TextInputProperties>
#include <bb/cascades/TextStyleDefinition>
#include <bb/cascades/TouchPropagationMode>
#include <bb/cascades/VerticalAlignment>
#include <QtCore/QCoreApplication>
#include "browser-home-thumbnail.h"
#include <QtCore/QPointer>

using namespace bb::cascades;

namespace {
const unsigned Chrome=0xff262626;
const unsigned Field=0xff191919;
const unsigned LeftPanel=0xff262626;
const unsigned Drawer=0xff000000;
const unsigned Separator=0xff191919;
const unsigned Primary=0xffeeeeee;
const unsigned Secondary=0xffc2c2c2;
const unsigned ActiveBlue=0xff008cd2;
const int ToolbarHeight=82;
const int AddressHeight=62;
const unsigned SelectedTab=0xff215d87;

/* English source strings; translations come from bb10browser_<lang>.qm. */
QString trText(const char* text){return QCoreApplication::translate("BB10BrowserShell",text);}
// Leave movement to Cascades spatial navigation. Consume just the switch
// so a physical press and a generated tap cannot both activate an item.
TrackpadHandler* navigationButton(Container* target)
{
    target->setFocusPolicy(FocusPolicy::Key);
    target->navigation()->setFocusPolicy(NavigationFocusPolicy::Focusable);
    target->navigation()->setDefaultHighlightEnabled(true);
    TrackpadHandler* pad=TrackpadHandler::create();
    pad->setConsumeTrackpadEvents(ConsumeTrackpadEvent::Press|ConsumeTrackpadEvent::Release);
    target->addEventHandler(pad);
    return pad;
}

Container* vertical(){return Container::create().layout(StackLayout::create().orientation(LayoutOrientation::TopToBottom));}
Container* horizontal(){return Container::create().layout(StackLayout::create().orientation(LayoutOrientation::LeftToRight));}
void grow(Control* control){control->setLayoutProperties(StackLayoutProperties::create().spaceQuota(1));}
BB10ShellAction* inlineAction(const char* text, int minWidth=0, ShellIcons::Icon graphic=ShellIcons::NoIcon)
{
    BB10ShellAction* action=new BB10ShellAction(QString::fromUtf8(text),BB10ShellAction::InlineAction,graphic);
    action->setMinWidth(minWidth);
    return action;
}
Container* addToolbarDivider(Container* toolbar,int height=30)
{
    Container* divider=Container::create();
    divider->setMinWidth(2);
    divider->setMaxWidth(2);
    divider->setMinHeight(height);
    divider->setMaxHeight(height);
    divider->setVerticalAlignment(VerticalAlignment::Center);
    divider->setBackground(Color::fromARGB(0xff474747));
    divider->setAccessibilityMode(A11yMode::Collapsed);
    toolbar->add(divider);
    return divider;
}
BB10ShellAction* addMenuAction(Container* menu, ShellIcons::Icon graphic)
{
    BB10ShellAction* action=new BB10ShellAction(QString(),BB10ShellAction::MenuItem,graphic);
    menu->add(action);
    return action;
}
Label* rowLabel(FontSize::Type size, unsigned color)
{
    Label* label=Label::create();
    label->setTextFormat(TextFormat::Plain);
    label->setTopMargin(0);
    label->setBottomMargin(0);
    label->setMinWidth(0);
    label->setAccessibilityMode(A11yMode::Collapsed);
    label->textStyle()->setColor(Color::fromARGB(color));
    if(size!=FontSize::Default)label->textStyle()->setFontSize(size);
    return label;
}

}

BB10ShellAction::BB10ShellAction(const QString& text, Presentation presentation, ShellIcons::Icon graphic)
    :m_icon(0),m_title(rowLabel(presentation==MenuItem?FontSize::Medium:FontSize::Default,Primary)),
     m_detail(presentation==TabItem?rowLabel(FontSize::XSmall,Secondary):0),m_thumbnail(0),m_graphic(0),m_accessibility(0),m_valid(false)
{
    const bool inlineControl=presentation==InlineAction;
    const bool tabRow=presentation==TabItem;
    setVerticalAlignment(VerticalAlignment::Center);
    setTopMargin(0);
    setBottomMargin(0);
    if(graphic!=ShellIcons::NoIcon){
        m_graphic=ImageView::create().image(ShellIcons::image(graphic));
        m_graphic->setPreferredSize(64,64);
        m_graphic->setHorizontalAlignment(HorizontalAlignment::Center);
        m_graphic->setVerticalAlignment(VerticalAlignment::Center);
        m_graphic->setAccessibilityMode(A11yMode::Collapsed);
        m_graphic->setTouchPropagationMode(TouchPropagationMode::None);
    }
    if(inlineControl){
        setLayout(DockLayout::create());
        setMinHeight(63);
        setLeftPadding(6);
        setRightPadding(6);
        m_title->setHorizontalAlignment(HorizontalAlignment::Center);
        m_title->setVerticalAlignment(VerticalAlignment::Center);
        add(m_title);
        if(m_graphic){m_title->setVisible(false);add(m_graphic);}
    }else{
        Container* row=this;
        if(tabRow)setLayout(StackLayout::create().orientation(LayoutOrientation::LeftToRight));
        else{
            setLayout(StackLayout::create().orientation(LayoutOrientation::TopToBottom));
            Container* divider=Container::create();
            divider->setHorizontalAlignment(HorizontalAlignment::Fill);
            divider->setMinHeight(2);divider->setMaxHeight(2);
            divider->setBackground(Color::fromARGB(Separator));
            add(divider);
            row=horizontal();row->setHorizontalAlignment(HorizontalAlignment::Fill);add(row);
        }
        setHorizontalAlignment(HorizontalAlignment::Fill);
        row->setMinHeight(tabRow?94:90);
        row->setLeftPadding(tabRow?18:22);
        row->setRightPadding(14);

        Container* iconSlot=Container::create().layout(DockLayout::create());
        const int iconSlotSize=tabRow?62:64;
        iconSlot->setMinWidth(iconSlotSize);
        iconSlot->setMaxWidth(iconSlotSize);
        iconSlot->setMinHeight(iconSlotSize);
        iconSlot->setVerticalAlignment(VerticalAlignment::Center);
        iconSlot->setRightMargin(tabRow?16:22);
        if(m_graphic)iconSlot->add(m_graphic);
        if(tabRow){
            m_icon=rowLabel(FontSize::Medium,Primary);
            m_icon->setText(text);
            m_icon->setHorizontalAlignment(HorizontalAlignment::Center);
            m_icon->setVerticalAlignment(VerticalAlignment::Center);
            iconSlot->add(m_icon);
            m_thumbnail=ImageView::create();
            m_thumbnail->setMaxHeight(iconSlotSize);
            m_thumbnail->setHorizontalAlignment(HorizontalAlignment::Fill);
            m_thumbnail->setVerticalAlignment(VerticalAlignment::Fill);
            m_thumbnail->setScalingMethod(ScalingMethod::AspectFill);
            m_thumbnail->setAccessibilityMode(A11yMode::Collapsed);
            m_thumbnail->setVisible(false);
            iconSlot->add(m_thumbnail);
        }
        row->add(iconSlot);

        Container* words=vertical();
        words->setMinWidth(0);
        words->setVerticalAlignment(VerticalAlignment::Center);
        grow(words);
        words->add(m_title);
        if(m_detail)words->add(m_detail);
        row->add(words);
    }

    TapHandler* tap=TapHandler::create();
    addGestureHandler(tap);
    m_accessibility=new CustomA11yObject(A11yRole::Button);
    ComponentA11ySpecialization* action=new ComponentA11ySpecialization();
    m_accessibility->addSpecialization(action);
    setAccessibility(m_accessibility);
    if(inlineControl)setText(text);
    TrackpadHandler* pad=navigationButton(this);
    connect(pad,SIGNAL(trackpad(bb::cascades::TrackpadEvent*)),this,SLOT(trackpadButton(bb::cascades::TrackpadEvent*)));
    m_valid=connect(tap,SIGNAL(tapped(bb::cascades::TapEvent*)),this,SLOT(tapped(bb::cascades::TapEvent*)))
        && connect(action,SIGNAL(activationRequested(bb::cascades::A11yComponentActivationEvent*)),
                   this,SLOT(activate(bb::cascades::A11yComponentActivationEvent*)));
}

void BB10ShellAction::setText(const QString& text, const QString& detail)
{
    m_title->setText(text);
    if(m_detail){
        m_detail->setVisible(!detail.isEmpty());
        m_detail->setText(detail);
    }
    m_accessibility->setName(detail.isEmpty()?text:text+QLatin1String(" ")+detail);
}

void BB10ShellAction::setEnabled(bool enabled)
{
    Container::setEnabled(enabled);
    m_accessibility->state()->setDisabled(!enabled);
    const Color ink=Color::fromARGB(enabled?Primary:0xff555555);
    m_title->textStyle()->setColor(ink);
    if(m_icon)m_icon->textStyle()->setColor(ink);
    if(m_graphic)m_graphic->setOpacity(enabled?1.0f:0.36f);
}

void BB10ShellAction::setGraphic(ShellIcons::Icon graphic)
{
    if(m_graphic)m_graphic->setImage(ShellIcons::image(graphic));
}

void BB10ShellAction::setActive(bool active)
{
    if(m_detail)m_detail->textStyle()->setColor(Color::fromARGB(active?Primary:Secondary));
    m_accessibility->state()->setSelected(active);
}

void BB10ShellAction::setThumbnail(const QByteArray& thumbnail)
{
    m_thumbnail->setVisible(!thumbnail.isEmpty());
    if(thumbnail.isEmpty())m_thumbnail->resetImage();
    else m_thumbnail->setImage(Image(thumbnail));
}

void BB10ShellAction::trackpadButton(bb::cascades::TrackpadEvent* event)
{
    if(!event)return;
    const TrackpadEventType::Type type=event->trackpadEventType();
    if(type==TrackpadEventType::Press)m_pressed=isFocused() && isEnabled();
    else if(type==TrackpadEventType::Cancel)m_pressed=false;
    else if(type==TrackpadEventType::Release){
        bool fire=m_pressed && isFocused() && isEnabled() && isVisible();
        m_pressed=false;
        if(fire)emit clicked();
    }
}

void BB10ShellAction::tapped(bb::cascades::TapEvent*)
{
    if(isEnabled())emit clicked();
}

void BB10ShellAction::activate(bb::cascades::A11yComponentActivationEvent* event)
{
    if(!event||!isEnabled())return;
    event->consume();
    emit clicked();
}

BB10BrowserShell::BB10BrowserShell(ForeignWindowControl* view,QObject* parent)
    :QObject(parent),m_valid(false),m_homeVisible(true),m_desktop(false),m_lastAddressFocus(false),m_menuReturnAddress(false),m_menu(0),m_capabilities(0),m_page(0),m_view(view),m_address(0),m_error(0),m_progress(0),m_home(0),m_left(0),m_right(0),m_body(0),m_go(0),m_back(0),m_forward(0),m_reload(0),m_mode(0),m_homeAction(0),m_bookmarks(0),m_history(0),m_private(0),m_newTab(0),m_settings(0),m_downloads(0),m_selectItems(0),m_addBookmark(0)
{
    for(int i=0;i<9;++i){m_tiles[i]=0;m_tileLabels[i]=0;m_tileTaps[i]=0;m_tileAccessibility[i]=0;m_tileActions[i]=0;}
    for(int i=0;i<MaxTabs;++i){m_tabRows[i]=0;m_tabOpen[i]=0;m_tabClose[i]=0;}
    if(!view || view->parent())return; // The view must be unattached.

    bool ok=true;
    Container* root=vertical();root->setBackground(Color::fromARGB(Field));
    Container* frame=Container::create().layout(DockLayout::create());
    root->setHorizontalAlignment(HorizontalAlignment::Fill);root->setVerticalAlignment(VerticalAlignment::Fill);
    frame->add(root);
    Container* body=Container::create().layout(DockLayout::create());grow(body);root->add(body);m_body=body;
    m_left=vertical();m_left->setPreferredWidth(510);m_left->setMinWidth(0);m_left->setBackground(Color::fromARGB(Drawer));
    /* The left menu scrolls: its fixed actions are followed by one row per
     * open tab (title to switch, a narrow button to close). */
    Container* leftContent=vertical();
    m_bookmarks=addMenuAction(leftContent,ShellIcons::Bookmarks);
    m_history=addMenuAction(leftContent,ShellIcons::History);
    m_private=addMenuAction(leftContent,ShellIcons::Private);
    m_newTab=addMenuAction(leftContent,ShellIcons::NewTab);
    bool tabsOk=true;
    for(int i=0;i<MaxTabs;++i){
        Container* line=horizontal();m_tabRows[i]=line;
        m_tabOpen[i]=new BB10ShellAction(QString::number(i+1),BB10ShellAction::TabItem);grow(m_tabOpen[i]);
        m_tabClose[i]=inlineAction("×",66);
        line->add(m_tabOpen[i]);line->add(m_tabClose[i]);line->setVisible(false);leftContent->add(line);
        tabsOk &=m_tabOpen[i]->isValid() && connect(m_tabOpen[i],SIGNAL(clicked()),this,SLOT(tabOpenClicked()));
        tabsOk &=m_tabClose[i]->isValid() && connect(m_tabClose[i],SIGNAL(clicked()),this,SLOT(tabCloseClicked()));
    }
    ScrollView* leftScroll=ScrollView::create().content(leftContent);
    leftScroll->setHorizontalAlignment(HorizontalAlignment::Fill);leftScroll->setVerticalAlignment(VerticalAlignment::Fill);
    m_left->add(leftScroll);
    m_left->setHorizontalAlignment(HorizontalAlignment::Left);m_left->setVerticalAlignment(VerticalAlignment::Fill);

    Container* content=vertical();content->setHorizontalAlignment(HorizontalAlignment::Fill);content->setVerticalAlignment(VerticalAlignment::Fill);body->add(content);
    m_home=vertical();grow(m_home);m_home->setBackground(Color::fromARGB(Field));
    m_home->setTopPadding(6);m_home->setLeftPadding(6);m_home->setRightPadding(6);m_home->setBottomPadding(6);
    m_incognitoHome=rowLabel(FontSize::Large,Secondary);
    m_incognitoHome->setHorizontalAlignment(HorizontalAlignment::Center);
    m_incognitoHome->setVisible(false);m_home->add(m_incognitoHome);
    for(int row=0;row<3;++row){
        Container* line=horizontal();grow(line);line->setBottomMargin(row<2?5:0);m_home->add(line);
        m_homeRows[row]=line;
        for(int column=0;column<3;++column){
            const int index=row*3+column;
            // Cascades Button has a fixed height; a container fills the whole
            // cell and a TapHandler preserves the full-sized touch target.
            Container* tile=Container::create().layout(DockLayout::create());m_tiles[index]=tile;
            grow(tile);tile->setMinWidth(0);tile->setMinHeight(0);
            tile->setHorizontalAlignment(HorizontalAlignment::Fill);tile->setVerticalAlignment(VerticalAlignment::Fill);
            tile->setTopMargin(3);tile->setBottomMargin(3);tile->setLeftMargin(3);tile->setRightMargin(3);
            ImageView* image=ImageView::create();m_tileImages[index]=image;
            image->setHorizontalAlignment(HorizontalAlignment::Fill);image->setVerticalAlignment(VerticalAlignment::Fill);
            image->setScalingMethod(ScalingMethod::AspectFill);
            image->setMinWidth(0);image->setMinHeight(0);
            image->setAccessibilityMode(A11yMode::Collapsed);image->setVisible(false);tile->add(image);
            Container* caption=vertical();m_tileCaptions[index]=caption;caption->setHorizontalAlignment(HorizontalAlignment::Fill);
            caption->setVerticalAlignment(VerticalAlignment::Bottom);caption->setBackground(Color::fromARGB(0xeb262626));
            caption->setLeftPadding(8);caption->setRightPadding(8);caption->setBottomPadding(6);tile->add(caption);
            Label* label=Label::create();m_tileLabels[index]=label;
            label->setMinWidth(0);label->setTopMargin(0);label->setBottomMargin(0);label->setTextFormat(TextFormat::Plain);
            label->setHorizontalAlignment(HorizontalAlignment::Fill);label->setAccessibilityMode(A11yMode::Collapsed);
            label->textStyle()->setColor(Color::fromARGB(Primary));label->textStyle()->setFontSize(FontSize::XSmall);caption->add(label);
            Label* host=Label::create();m_tileHosts[index]=host;
            host->setMinWidth(0);host->setTopMargin(0);host->setBottomMargin(0);host->setTextFormat(TextFormat::Plain);
            host->setHorizontalAlignment(HorizontalAlignment::Fill);host->setAccessibilityMode(A11yMode::Collapsed);
            host->textStyle()->setColor(Color::fromARGB(Secondary));host->textStyle()->setFontSize(FontSize::XXSmall);caption->add(host);
            m_tilePads[index]=navigationButton(tile);
            connect(m_tilePads[index],SIGNAL(trackpad(bb::cascades::TrackpadEvent*)),
                    this,SLOT(trackpadItem(bb::cascades::TrackpadEvent*)));
            TapHandler* tap=TapHandler::create();m_tileTaps[index]=tap;tile->addGestureHandler(tap);
            ok &=connect(tap,SIGNAL(tapped(bb::cascades::TapEvent*)),this,SLOT(activateTile()));
            CustomA11yObject* accessibility=new CustomA11yObject(A11yRole::Button);
            ComponentA11ySpecialization* action=new ComponentA11ySpecialization();
            accessibility->addSpecialization(action);tile->setAccessibility(accessibility);
            m_tileAccessibility[index]=accessibility;m_tileActions[index]=action;
            ok &=connect(action,SIGNAL(activationRequested(bb::cascades::A11yComponentActivationEvent*)),
                         this,SLOT(activateAccessibleTile(bb::cascades::A11yComponentActivationEvent*)));
            line->add(tile);
        }
    }
    content->add(m_home);grow(view);view->setHorizontalAlignment(HorizontalAlignment::Fill);view->setVerticalAlignment(VerticalAlignment::Fill);content->add(view);
    // Visible only for the handoff from the native home to the first web frame.
    m_initialLoad=Container::create().layout(DockLayout::create());
    m_initialLoad->setHorizontalAlignment(HorizontalAlignment::Fill);
    m_initialLoad->setVerticalAlignment(VerticalAlignment::Fill);
    m_initialLoad->setBackground(Color::fromARGB(0xfff3f3f3));
    m_initialLoad->setTouchPropagationMode(TouchPropagationMode::None);
    m_initialHost=rowLabel(FontSize::Medium,0xff454545);
    m_initialHost->setHorizontalAlignment(HorizontalAlignment::Center);
    m_initialHost->setVerticalAlignment(VerticalAlignment::Center);
    m_initialLoad->add(m_initialHost);
    m_initialLoad->setVisible(false);
    body->add(m_initialLoad);
    m_pinchLayer=Container::create().layout(AbsoluteLayout::create());
    m_pinchLayer->setMinWidth(0);m_pinchLayer->setMinHeight(0);
    m_pinchLayer->setHorizontalAlignment(HorizontalAlignment::Fill);
    m_pinchLayer->setVerticalAlignment(VerticalAlignment::Fill);
    m_pinchLayer->setClipContentToBounds(true);
    m_pinchLayer->setTouchPropagationMode(TouchPropagationMode::None);
    m_pinchLayer->setAccessibilityMode(A11yMode::Collapsed);
    m_pinchLayer->setVisible(false);
    m_pinchBacking=ImageView::create();
    m_pinchBacking->setScalingMethod(ScalingMethod::Fill);
    m_pinchBacking->setVisible(false);
    m_pinchLayer->add(m_pinchBacking);
    m_pinchImage=ImageView::create();
    m_pinchImage->setScalingMethod(ScalingMethod::Fill);
    m_pinchImage->setLayoutProperties(AbsoluteLayoutProperties::create().x(0).y(0));
    m_pinchLayer->add(m_pinchImage);
    body->add(m_pinchLayer);
    m_right=vertical();m_right->setPreferredWidth(504);m_right->setMinWidth(0);m_right->setBackground(Color::fromARGB(Drawer));
    m_zoomMinus=inlineAction("−");m_zoomReset=inlineAction("");m_zoomPlus=inlineAction("+");
    m_zoomControls=horizontal();m_zoomControls->setVisible(false);
    grow(m_zoomMinus);grow(m_zoomReset);grow(m_zoomPlus);
    m_zoomControls->add(m_zoomMinus);addToolbarDivider(m_zoomControls);
    m_zoomControls->add(m_zoomReset);addToolbarDivider(m_zoomControls);m_zoomControls->add(m_zoomPlus);
    Container* rightContent=vertical();
    m_homeAction=addMenuAction(rightContent,ShellIcons::Home);
    m_addBookmark=addMenuAction(rightContent,ShellIcons::AddBookmark);
    m_reload=addMenuAction(rightContent,ShellIcons::Reload);
    m_mode=addMenuAction(rightContent,ShellIcons::Desktop);
    m_zoomAction=addMenuAction(rightContent,ShellIcons::Zoom);
    rightContent->add(m_zoomControls);
    m_settings=addMenuAction(rightContent,ShellIcons::Settings);
    m_downloads=addMenuAction(rightContent,ShellIcons::Downloads);
    m_selectItems=addMenuAction(rightContent,ShellIcons::SelectItems);
    m_forward=addMenuAction(rightContent,ShellIcons::Forward);
    Container* rightStack=vertical();
    m_rightMenuSpacer=Container::create();m_rightMenuSpacer->setPreferredHeight(0);
    rightStack->add(m_rightMenuSpacer);rightStack->add(rightContent);
    Container* bottomLine=Container::create();
    bottomLine->setMinHeight(2);bottomLine->setMaxHeight(2);
    bottomLine->setHorizontalAlignment(HorizontalAlignment::Fill);
    bottomLine->setBackground(Color::fromARGB(Separator));rightStack->add(bottomLine);
    ScrollView* rightScroll=ScrollView::create().content(rightStack);
    rightScroll->setHorizontalAlignment(HorizontalAlignment::Fill);rightScroll->setVerticalAlignment(VerticalAlignment::Fill);
    m_right->add(rightScroll);
    m_drawerFrame=LayoutUpdateHandler::create(rightScroll);
    m_actionFrame=LayoutUpdateHandler::create(rightContent);
    ok &=connect(m_drawerFrame,SIGNAL(layoutFrameChanged(QRectF)),this,SLOT(alignRightMenu()));
    ok &=connect(m_actionFrame,SIGNAL(layoutFrameChanged(QRectF)),this,SLOT(alignRightMenu()));
    m_right->setHorizontalAlignment(HorizontalAlignment::Right);m_right->setVerticalAlignment(VerticalAlignment::Fill);
    /* Overlay menus without resizing/reflowing the live WebKit surface. */
    m_menuShade=Container::create();
    m_menuShade->setHorizontalAlignment(HorizontalAlignment::Fill);
    m_menuShade->setVerticalAlignment(VerticalAlignment::Fill);
    m_menuShade->setBackground(Color::fromARGB(0x63050a12));
    m_menuShade->setAccessibilityMode(A11yMode::Collapsed);
    m_menuShade->setVisible(false);
    TapHandler* shadeTap=TapHandler::create();m_menuShade->addGestureHandler(shadeTap);
    ok &=connect(shadeTap,SIGNAL(tapped(bb::cascades::TapEvent*)),this,SLOT(dismissMenuFromPage()));
    m_left->navigation()->setChildrenBehavior(ChildrenNavigationBehavior::Contained);
    m_right->navigation()->setChildrenBehavior(ChildrenNavigationBehavior::Contained);
    m_menuShade->navigation()->setFocusPolicy(NavigationFocusPolicy::NotFocusable);
    m_menuShade->navigation()->setDefaultHighlightEnabled(false);
    frame->add(m_menuShade);
    frame->add(m_left);frame->add(m_right);

    m_error=Label::create();m_error->setMultiline(true);m_error->setVisible(false);root->add(m_error);
    m_compactBar=Container::create().layout(DockLayout::create());
    m_compactBar->setBackground(Color::fromARGB(Field));
    m_compactBar->setHorizontalAlignment(HorizontalAlignment::Fill);
    m_compactBar->setMinHeight(34);m_compactBar->setMaxHeight(34);m_compactBar->setVisible(false);
    m_progress=ProgressIndicator::create().from(0).to(1).value(0);
    m_progress->setHorizontalAlignment(HorizontalAlignment::Fill);m_progress->setVerticalAlignment(VerticalAlignment::Center);
    m_progress->setAccessibilityMode(A11yMode::Collapsed);m_compactBar->add(m_progress);
    m_compactAddress=Label::create();m_compactAddress->setHorizontalAlignment(HorizontalAlignment::Fill);
    m_compactAddress->setVerticalAlignment(VerticalAlignment::Center);
    m_compactAddress->setTextFormat(TextFormat::Plain);m_compactAddress->setAccessibilityMode(A11yMode::Collapsed);
    m_compactAddress->textStyle()->setColor(Color::fromARGB(Primary));
    m_compactBar->setLeftPadding(12);m_compactBar->setRightPadding(12);m_compactBar->add(m_compactAddress);
    TapHandler* compactTap=TapHandler::create();m_compactBar->addGestureHandler(compactTap);
    ok &=connect(compactTap,SIGNAL(tapped(bb::cascades::TapEvent*)),this,SLOT(expandAddressBar()));
    m_compactAccessibility=new CustomA11yObject(A11yRole::Button);
    ComponentA11ySpecialization* compactAction=new ComponentA11ySpecialization();
    m_compactAccessibility->addSpecialization(compactAction);m_compactBar->setAccessibility(m_compactAccessibility);
    ok &=connect(compactAction,SIGNAL(activationRequested(bb::cascades::A11yComponentActivationEvent*)),
                 this,SLOT(activateCompactAddress(bb::cascades::A11yComponentActivationEvent*)));
    root->add(m_compactBar);
    /* There is deliberately no on-screen key strip here. An earlier build put
     * Ctrl/arrow/Home/End buttons above the toolbar, reasoning from the Q10's
     * missing Ctrl key; in use they were dead weight. Caret movement and
     * Chinese candidate selection belong to the platform: BB10's own input
     * method draws the candidate bar and owns touch selection, and a second
     * set of buttons only competes with it. */
    m_toolbar=horizontal();m_toolbar->setBackground(Color::fromARGB(Chrome));
    m_toolbar->setMinHeight(ToolbarHeight);
    m_toolbar->setMaxHeight(ToolbarHeight);
    m_tabsButton=inlineAction("",106,ShellIcons::Tabs);
    m_back=inlineAction("‹",68);
    m_address=TextField::create();m_address->setInputMode(TextFieldInputMode::Url);m_address->setFocusPolicy(FocusPolicy::Touch);m_address->setMinWidth(0);
    m_address->setVerticalAlignment(VerticalAlignment::Center);
    m_address->setBackgroundVisible(false);
    m_address->textStyle()->setColor(Color::fromARGB(Primary));
    m_go=inlineAction("",85);
    m_moreButton=inlineAction("",106,ShellIcons::More);
    m_toolbar->add(m_tabsButton);
    m_tabsDivider=addToolbarDivider(m_toolbar,AddressHeight);
    m_toolbar->add(m_back);
    m_backDivider=addToolbarDivider(m_toolbar,AddressHeight);
    Container* addressWell=Container::create().layout(DockLayout::create());
    m_addressWell=addressWell;
    m_addressPad=navigationButton(addressWell);
    connect(m_addressPad,SIGNAL(trackpad(bb::cascades::TrackpadEvent*)),
            this,SLOT(trackpadItem(bb::cascades::TrackpadEvent*)));
    // Navigating past the URL should not enter editing or consume lateral moves.
    m_address->navigation()->setFocusPolicy(NavigationFocusPolicy::NotFocusable);
    addressWell->setMinWidth(0);grow(addressWell);
    addressWell->setVerticalAlignment(VerticalAlignment::Fill);
    addressWell->setLeftMargin(18);addressWell->setRightMargin(18);
    // Keep the button and focus highlight full height. Only the dark inset
    // is shorter, with the same centre and extent as the dividers.
    m_addressSurface=Container::create();
    m_addressSurface->setHorizontalAlignment(HorizontalAlignment::Fill);
    m_addressSurface->setVerticalAlignment(VerticalAlignment::Center);
    m_addressSurface->setMinHeight(AddressHeight);
    m_addressSurface->setMaxHeight(AddressHeight);
    m_addressSurface->setBackground(Color::fromARGB(Field));
    m_addressSurface->setTouchPropagationMode(TouchPropagationMode::None);
    m_addressSurface->setAccessibilityMode(A11yMode::Collapsed);
    addressWell->add(m_addressSurface);
    m_address->setHorizontalAlignment(HorizontalAlignment::Fill);
    addressWell->add(m_address);m_toolbar->add(addressWell);
    m_goDivider=addToolbarDivider(m_toolbar,AddressHeight);
    m_toolbar->add(m_go);
    m_moreDivider=addToolbarDivider(m_toolbar,AddressHeight);
    m_toolbar->add(m_moreButton);
    Container* toolbarItems[]={m_tabsButton,m_back,m_addressWell,m_go,m_moreButton};
    for(Container* item:toolbarItems){
        item->setVerticalAlignment(VerticalAlignment::Fill);
        item->setMinHeight(ToolbarHeight);
        item->setTopMargin(0);
        item->setBottomMargin(0);
        item->navigation()->setDefaultHighlightEnabled(false);
        ok &=connect(item->navigation(),SIGNAL(wantsHighlightChanged(bool)),this,SLOT(updateToolbarHighlight()));
        ok &=connect(item,SIGNAL(focusedChanged(bool)),this,SLOT(updateToolbarHighlight()));
    }
    m_address->navigation()->setDefaultHighlightEnabled(false);
    TrackpadHandler* editPad=TrackpadHandler::create();
    editPad->setConsumeTrackpadEvents(ConsumeTrackpadEvent::Right);
    m_address->addEventHandler(editPad);
    ok &=connect(editPad,SIGNAL(trackpad(bb::cascades::TrackpadEvent*)),
                 this,SLOT(editTrackpad(bb::cascades::TrackpadEvent*)));
    root->add(m_toolbar);
    m_homeSelectionBar=horizontal();m_homeSelectionBar->setBackground(Color::fromARGB(Chrome));
    m_cancelHome=inlineAction("");m_deleteHome=inlineAction("");grow(m_cancelHome);grow(m_deleteHome);
    m_homeSelectionBar->add(m_cancelHome);addToolbarDivider(m_homeSelectionBar);m_homeSelectionBar->add(m_deleteHome);
    root->add(m_homeSelectionBar);m_homeSelectionBar->setVisible(false);
    ok &=connect(m_cancelHome,SIGNAL(clicked()),this,SLOT(cancelHomeSelection()));
    ok &=connect(m_deleteHome,SIGNAL(clicked()),this,SLOT(deleteHomeSelection()));
    m_page=Page::create().content(frame);
    m_backShortcut=new DeviceShortcut(DeviceShortcuts::BackTap);
    m_backShortcut->setEnabled(false);
    m_page->addShortcut(m_backShortcut);
    ok &=connect(m_backShortcut,SIGNAL(triggered()),this,SLOT(deviceBack()));

    ok &=connect(m_tabsButton,SIGNAL(clicked()),this,SLOT(toggleLeftMenu()));
    ok &=connect(m_moreButton,SIGNAL(clicked()),this,SLOT(toggleRightMenu()));
    ok &=connect(m_go,SIGNAL(clicked()),this,SLOT(goClicked()));
    ok &=connect(m_address->input(),SIGNAL(submitted(bb::cascades::AbstractTextControl*)),this,SLOT(submitAddress()));
    ok &=connect(m_address,SIGNAL(focusedChanged(bool)),this,SLOT(addressFocusChanged(bool)));
    ok &=connect(m_address,SIGNAL(textChanging(QString)),this,SLOT(addressTextChanging(QString)));
    ok &=connect(m_view,SIGNAL(focusedChanged(bool)),this,SLOT(webFocusChanged(bool)));
    ok &=connect(m_back,SIGNAL(clicked()),this,SLOT(requestBack()));
    ok &=connect(m_forward,SIGNAL(clicked()),this,SLOT(requestForward()));
    ok &=connect(m_reload,SIGNAL(clicked()),this,SLOT(requestReload()));
    ok &=connect(m_mode,SIGNAL(clicked()),this,SLOT(requestDesktop()));
    ok &=connect(m_zoomAction,SIGNAL(clicked()),this,SLOT(showPageZoom()));
    ok &=connect(m_zoomMinus,SIGNAL(clicked()),this,SLOT(decreasePageZoom()));
    ok &=connect(m_zoomReset,SIGNAL(clicked()),this,SLOT(resetPageZoom()));
    ok &=connect(m_zoomPlus,SIGNAL(clicked()),this,SLOT(increasePageZoom()));
    ok &=connect(m_homeAction,SIGNAL(clicked()),this,SLOT(requestHome()));
    ok &=connect(m_bookmarks,SIGNAL(clicked()),this,SLOT(requestBookmarks()));
    ok &=connect(m_addBookmark,SIGNAL(clicked()),this,SLOT(requestAddBookmark()));
    ok &=connect(m_history,SIGNAL(clicked()),this,SLOT(requestHistory()));
    ok &=connect(m_private,SIGNAL(clicked()),this,SLOT(requestPrivate()));
    ok &=connect(m_newTab,SIGNAL(clicked()),this,SLOT(requestNewTab()));
    ok &=connect(m_settings,SIGNAL(clicked()),this,SLOT(requestSettings()));
    ok &=connect(m_downloads,SIGNAL(clicked()),this,SLOT(requestDownloads()));
    ok &=connect(m_selectItems,SIGNAL(clicked()),this,SLOT(requestSelectItems()));
    BB10ShellAction* actions[]={m_bookmarks,m_history,m_private,m_newTab,m_homeAction,m_addBookmark,
        m_forward,m_reload,m_mode,m_zoomAction,m_settings,m_downloads,m_selectItems,
        m_tabsButton,m_back,m_go,m_moreButton,m_zoomMinus,m_zoomReset,m_zoomPlus};
    for(unsigned i=0;i<sizeof(actions)/sizeof(actions[0]);++i)ok &=actions[i]->isValid();
    m_view->setVisible(false);m_left->setVisible(false);m_right->setVisible(false);
    m_valid=ok && tabsOk;retranslate();
}

void BB10BrowserShell::retranslate()
{
    if(!m_page)return;
    m_tabsButton->setText(trText(QT_TRANSLATE_NOOP("BB10BrowserShell","Tabs (%1)")).arg(m_tabInfo.size()));
    m_moreButton->setText(trText(QT_TRANSLATE_NOOP("BB10BrowserShell","More actions")));
    m_bookmarks->setText(trText(QT_TRANSLATE_NOOP("BB10BrowserShell","Bookmarks")));
    m_history->setText(trText(QT_TRANSLATE_NOOP("BB10BrowserShell","History")));
    m_private->setText(m_incognito?trText(QT_TRANSLATE_NOOP("BB10BrowserShell","Exit Incognito Mode")):trText(QT_TRANSLATE_NOOP("BB10BrowserShell","Incognito Mode")));
    m_incognitoHome->setText(trText(QT_TRANSLATE_NOOP("BB10BrowserShell","Incognito Mode")));
    m_newTab->setText(trText(QT_TRANSLATE_NOOP("BB10BrowserShell","New Tab")));
    m_homeAction->setText(trText(QT_TRANSLATE_NOOP("BB10BrowserShell","Home")));
    m_zoomAction->setText(trText(QT_TRANSLATE_NOOP("BB10BrowserShell","Page zoom")));
    m_addBookmark->setText(trText(QT_TRANSLATE_NOOP("BB10BrowserShell","Add Bookmark")));
    m_reload->setText(trText(QT_TRANSLATE_NOOP("BB10BrowserShell","Reload")));
    m_settings->setText(trText(QT_TRANSLATE_NOOP("BB10BrowserShell","Settings")));
    m_downloads->setText(trText(QT_TRANSLATE_NOOP("BB10BrowserShell","Downloads")));
    m_selectItems->setText(trText(QT_TRANSLATE_NOOP("BB10BrowserShell","Select Items")));
    m_forward->setText(trText(QT_TRANSLATE_NOOP("BB10BrowserShell","Forward")));
    for(int i=0;i<m_tabInfo.size();++i)updateTabRow(i);
}

void BB10BrowserShell::setCapabilities(unsigned capabilities){m_capabilities=m_valid?capabilities:0;refresh();}
void BB10BrowserShell::setRecentVisits(const QVariantList& visits)
{
    m_recentVisits.clear();
    QList<BB10HomeTile> tiles;
    QSet<qint64> available;
    foreach(const QVariant& value,visits){
        QVariantMap visit=value.toMap();
        BB10HomeTile tile;tile.url=QUrl(visit.value("url").toString());tile.title=visit.value("title").toString();
        if(!tile.url.isValid() || tile.url.host().isEmpty() || !tile.url.userInfo().isEmpty() ||
           (tile.url.scheme()!="http" && tile.url.scheme()!="https"))continue;
        tile.thumbnail=visit.value("thumbnail").toByteArray();
        tiles.append(tile);m_recentVisits.append(value);available.insert(visit.value("id").toLongLong());
        if(tiles.size()==9)break;
    }
    const bool hadSelection=!m_selectedVisits.isEmpty();
    m_selectedVisits.intersect(available);
    if(hadSelection && m_selectedVisits.isEmpty() && m_selectingHome)m_selectingHome=false;
    setHomeTiles(tiles);
}
void BB10BrowserShell::setHomeTiles(const QList<BB10HomeTile>& tiles)
{
    m_entries.clear();
    for(int i=0;i<tiles.size() && m_entries.size()<9;++i){
        const BB10HomeTile& tile=tiles.at(i);QString scheme=tile.url.scheme().toLower();
        if(tile.url.isValid() && !tile.url.host().isEmpty() && tile.url.userInfo().isEmpty() &&
            (scheme=="http" || scheme=="https"))m_entries.append(tile);
    }
    m_dirtyHomeThumbnails=(1u<<9)-1;
    if(m_homeVisible && !incognito())refreshHomeThumbnailImages();
    refresh();
}
bool BB10BrowserShell::hasHomeTile(const QUrl& url) const
{
    const QByteArray key=homeThumbnailKey(url);
    for(int i=0;i<m_entries.size();++i)if(homeThumbnailKey(m_entries.at(i).url)==key)return true;
    return false;
}
void BB10BrowserShell::setHomeThumbnail(const QUrl& url,const QByteArray& thumbnail)
{
    if(thumbnail.isEmpty()||thumbnail.size()>128*1024)return;
    const QByteArray key=homeThumbnailKey(url);
    bool changed=false;
    for(int i=0;i<m_entries.size();++i){
        if(homeThumbnailKey(m_entries.at(i).url)!=key||m_entries.at(i).thumbnail==thumbnail)continue;
        m_entries[i].thumbnail=thumbnail;
        m_dirtyHomeThumbnails|=1u<<i;
        changed=true;
    }
    if(!changed)return;
    emit homeThumbnailChanged(url,thumbnail);
    if(m_homeVisible)refreshHomeThumbnailImages();
    if(m_menu==1)for(int i=0;i<m_tabInfo.size();++i)updateTabThumbnail(i);
}
void BB10BrowserShell::refreshHomeThumbnailImages()
{
    for(int i=0;i<9;++i)
        if(m_dirtyHomeThumbnails&(1u<<i))updateHomeTileImage(i);
    m_dirtyHomeThumbnails=0;
}
void BB10BrowserShell::updateHomeTileImage(int index)
{
    ImageView* view=m_tileImages[index];
    const QByteArray thumbnail=index<m_entries.size()?m_entries.at(index).thumbnail:QByteArray();
    if(thumbnail.isEmpty())view->resetImage();
    else view->setImage(Image(thumbnail));
    view->setVisible(!thumbnail.isEmpty());
}
bool BB10BrowserShell::setAddressText(const QString& text)
{
    if(m_currentAddress!=text){m_currentAddress=text;updateAddressBar();}
    /* Keep text the user typed until it is submitted or abandoned by going
     * back to the page; tapping the toolbar button removes focus first. */
    if(!m_address || m_addressEditing || m_address->isFocused() || m_addressEdited)return false;
    if(m_address->text()!=text)m_address->setText(text);
    return true;
}
void BB10BrowserShell::setErrorMessage(const QString& text)
{if(m_error){if(m_error->text()!=text)m_error->setText(text);if(m_error->isVisible()!=!text.isEmpty())m_error->setVisible(!text.isEmpty());}}
QString BB10BrowserShell::errorMessage() const
{return m_error?m_error->text():QString();}

void BB10BrowserShell::showInitialLoad(const QString& host)
{
    m_initialHost->setText(host);
    m_initialLoad->setVisible(true);
}
void BB10BrowserShell::hideInitialLoad()
{
    m_initialLoad->setVisible(false);
    m_initialHost->setText(QString());
}
bool BB10BrowserShell::initialLoadVisible() const
{return m_initialLoad && m_initialLoad->isVisible();}

void BB10BrowserShell::setLoading(bool loading)
{
    if(!m_progress || m_loadingNow==loading)return;
    m_loadingNow=loading;
    if(loading)m_progress->setValue(0.05f);
    updateAddressBar();
    updateGoButton();
}
void BB10BrowserShell::setLoadProgress(double progress)
{
    if(!m_progress || !m_loadingNow)return;
    /* Never show an empty bar: WebKit starts at about 0.1. */
    float value=progress<0.05?0.05f:(progress>1.0?1.0f:(float)progress);
    if(m_progress->value()!=value)m_progress->setValue(value);
}
/* The toolbar button follows the stock browser: "Go" while the address is
 * being edited (or on the home page), stop while a page loads, reload
 * otherwise. */
void BB10BrowserShell::updateGoButton()
{
    if(!m_go)return;
    const bool editing=m_addressEditing;
    m_backShortcut->setEnabled(editing || menuOpen() || m_libraryVisible);
    m_address->navigation()->setFocusPolicy(editing?NavigationFocusPolicy::Focusable:NavigationFocusPolicy::NotFocusable);
    m_addressWell->navigation()->setFocusPolicy(editing?NavigationFocusPolicy::NotFocusable:NavigationFocusPolicy::Focusable);
    m_address->setFocusPolicy(editing?FocusPolicy::KeyAndTouch:FocusPolicy::Touch);
    m_tabsButton->setVisible(!editing);
    m_tabsDivider->setVisible(!editing);
    m_moreButton->setVisible(!editing);
    m_moreDivider->setVisible(!editing);
    m_back->setVisible(!editing && !m_homeVisible);
    m_backDivider->setVisible(!editing && !m_homeVisible);
    const bool showAction=editing || (!m_homeVisible && m_loadingNow);
    m_go->setVisible(showAction);
    m_goDivider->setVisible(showAction);
    if(editing){m_go->setText(trText(QT_TRANSLATE_NOOP("BB10BrowserShell","Go")));m_go->setEnabled(can(Navigate));}
    else if(m_loadingNow){m_go->setText(QString::fromUtf8("\u2715"));m_go->setEnabled(true);}
    else {m_go->setText(QString::fromUtf8("\u21bb"));m_go->setEnabled(can(Reload));}
    // Skip hidden and disabled controls. Up from any toolbar action returns
    // to the document, while Home uses spatial navigation into its tiles.
    updateToolbarHighlight();
    if(editing){
        m_address->navigation()->setRight(m_go);
        m_go->navigation()->setLeft(m_address);
        m_go->navigation()->resetRight();
        return;
    }
    m_address->navigation()->resetRight();
    Container* row[]={m_tabsButton,m_back,m_addressWell,m_go,m_moreButton};
    Container* previous=0;
    for(unsigned i=0;i<sizeof(row)/sizeof(*row);++i){
        Container* item=row[i];
        if(!item->isVisible() || !item->isEnabled())continue;
        item->navigation()->setUp(m_homeVisible?0:m_view);
        item->navigation()->setLeft(previous);
        if(previous)previous->navigation()->setRight(item);
        previous=item;
    }
    if(previous)previous->navigation()->resetRight();
}
void BB10BrowserShell::goClicked()
{
    if(m_addressEditing || m_homeVisible){submitAddress();return;}
    if(m_loadingNow){closeMenus(false);emit stopRequested();return;}
    requestReload();
}
void BB10BrowserShell::setHomeVisible(bool visible)
{
    if(!m_valid || m_homeVisible==visible)return;
    m_selectingHome=false;m_selectedVisits.clear();
    if(visible){hideInitialLoad();refreshHomeThumbnailImages();}
    m_addressEditing=false;
    closeMenus(false);m_addressExpanded=false;m_homeVisible=visible;m_home->setVisible(visible);m_view->setVisible(!visible);
    if(visible){m_addressEdited=false;m_currentAddress.clear();m_address->setText(QString());}
    refresh();emit webVisibilityRequested(!visible);
}
void BB10BrowserShell::setDesktopMode(bool desktop){m_desktop=desktop;refresh();}
void BB10BrowserShell::setIncognito(bool enabled)
{
    if(m_incognito==enabled)return;
    m_incognito=enabled;
    m_tabsButton->setGraphic(enabled?ShellIcons::Private:ShellIcons::Tabs);
    m_addressEdited=false;m_currentAddress.clear();m_address->setText(QString());m_addressEdited=false;
    m_incognitoHome->setVisible(enabled);
    for(int row=0;row<3;++row)m_homeRows[row]->setVisible(!enabled);
    m_private->setActive(enabled);
    retranslate();
    refresh();
    emit incognitoChanged(enabled);
}
void BB10BrowserShell::setPageZoomAvailable(bool available){m_pageZoomAvailable=available;refresh();}
void BB10BrowserShell::showPinchPreview(const bb::ImageData& image, const QPointF& anchor, unsigned background)
{
    m_pinchLayer->setBackground(Color::fromARGB(background));
    m_pinchImage->setImage(Image(image));
    m_pinchImage->setPreferredSize(image.width(),image.height());
    m_pinchImage->setPivotX(anchor.x()-image.width()/2.0);
    m_pinchImage->setPivotY(anchor.y()-image.height()/2.0);
    m_pinchImage->setScale(1.0f);
    m_pinchLayer->setVisible(true);
}
void BB10BrowserShell::setPinchPreviewBacking(const bb::ImageData& image, const QRect& viewportRect, const QPointF& anchor)
{
    m_pinchBacking->setImage(Image(image));
    m_pinchBacking->setPreferredSize(viewportRect.width(),viewportRect.height());
    m_pinchBacking->setLayoutProperties(AbsoluteLayoutProperties::create().x(viewportRect.x()).y(viewportRect.y()));
    m_pinchBacking->setPivotX(anchor.x()-viewportRect.x()-viewportRect.width()/2.0);
    m_pinchBacking->setPivotY(anchor.y()-viewportRect.y()-viewportRect.height()/2.0);
    m_pinchBackingAvailable=true;
}
double BB10BrowserShell::pinchPreviewFactor(double requested) const
{
    return requested<1 && !m_pinchBackingAvailable ? 1 : requested;
}
void BB10BrowserShell::scalePinchPreview(double factor)
{
    const bool shrink=factor<1.0;
    m_pinchBacking->setVisible(shrink&&m_pinchBackingAvailable);
    if(shrink&&m_pinchBackingAvailable)m_pinchBacking->setScale(factor);
    // Until the backing pixels are ready, keep the complete last frame.
    m_pinchImage->setScale(pinchPreviewFactor(factor));
}
void BB10BrowserShell::hidePinchPreview()
{
    m_pinchLayer->setVisible(false);
    m_pinchImage->resetImage();
    m_pinchBacking->setVisible(false);
    m_pinchBacking->resetImage();
    m_pinchBackingAvailable=false;
}
void BB10BrowserShell::setPageZoomPercent(int percent)
{
    m_zoomReset->setText(QString::number(percent)+QLatin1Char('%'));
    m_zoomMinus->setEnabled(percent>50);m_zoomPlus->setEnabled(percent<200);
}
void BB10BrowserShell::showPageZoom(){m_zoomControls->setVisible(!m_zoomControls->isVisible());}
void BB10BrowserShell::decreasePageZoom(){emit pageZoomRequested(-1);}
void BB10BrowserShell::resetPageZoom(){emit pageZoomRequested(0);}
void BB10BrowserShell::increasePageZoom(){emit pageZoomRequested(1);}
void BB10BrowserShell::dismissMenus(bool restoreFocus){if(m_valid)closeMenus(restoreFocus);}
void BB10BrowserShell::refresh()
{
    if(!m_page)return;
    m_addressWell->setEnabled(can(Navigate));
    m_address->setEnabled(can(Navigate));m_address->setHintText(can(Navigate) && can(Search)?trText(QT_TRANSLATE_NOOP("BB10BrowserShell","Type search or address")):trText(QT_TRANSLATE_NOOP("BB10BrowserShell","Enter address")));m_back->setEnabled(can(Back));m_forward->setEnabled(can(Forward));m_reload->setEnabled(can(Reload));
    m_mode->setVisible(!m_homeVisible || can(DesktopMode));
    m_homeAction->setVisible(!m_homeVisible);
    m_addBookmark->setVisible(!m_homeVisible);
    m_reload->setVisible(!m_homeVisible);
    m_mode->setEnabled(can(DesktopMode));m_mode->setText(m_desktop?trText(QT_TRANSLATE_NOOP("BB10BrowserShell","Mobile Version")):trText(QT_TRANSLATE_NOOP("BB10BrowserShell","Desktop Version")));
    m_zoomAction->setVisible(m_pageZoomAvailable&&!m_homeVisible);
    m_homeAction->setEnabled(can(Home));m_bookmarks->setEnabled(can(Bookmarks));
    /* Saving needs a page: only while the web page is showing. */
    m_addBookmark->setEnabled(can(Bookmarks) && !m_homeVisible);m_history->setEnabled(can(History));
    m_private->setEnabled(can(PrivateBrowse));m_newTab->setEnabled(can(NewTab));m_settings->setEnabled(can(Settings));m_downloads->setEnabled(can(Downloads));m_selectItems->setEnabled(can(SelectItems) && (m_libraryVisible || !m_recentVisits.isEmpty()));
    m_selectItems->setVisible(m_libraryVisible || (m_homeVisible && !incognito()));
    m_cancelHome->setText(trText(QT_TRANSLATE_NOOP("BB10BrowserShell","Cancel")));m_deleteHome->setText(trText(QT_TRANSLATE_NOOP("BB10BrowserShell","Delete (%1)")).arg(m_selectedVisits.size()));
    m_deleteHome->setEnabled(!m_selectedVisits.isEmpty());m_homeSelectionBar->setVisible(m_selectingHome);
    updateGoButton();
    updateAddressBar();
    for(int i=0;i<9;++i){
        const bool filled=!m_incognito && i<m_entries.size(),enabled=filled && can(Navigate);
        m_tiles[i]->setEnabled(enabled);m_tileAccessibility[i]->state()->setDisabled(!enabled);
        m_tiles[i]->setBackground(Color::fromARGB(filled?0xff343434:LeftPanel));
        const bool selected=filled && i<m_recentVisits.size() && m_selectingHome &&
                            m_selectedVisits.contains(m_recentVisits.at(i).toMap().value("id").toLongLong());
        m_tileCaptions[i]->setBackground(Color::fromARGB(selected?SelectedTab:0xeb262626));
        m_tileAccessibility[i]->state()->setSelected(selected);
        m_tileCaptions[i]->setVisible(filled);
        if(filled){
            QString title=m_entries.at(i).title.simplified();if(title.isEmpty())title=m_entries.at(i).url.host();
            const QString host=m_entries.at(i).url.host();
            m_tileAccessibility[i]->setName(title+" "+host);
            m_tileLabels[i]->setText((selected?QString::fromUtf8("✓ "):QString())+title.left(40));
            m_tileHosts[i]->setText(host.startsWith(QLatin1String("www."))?host.mid(4):host);
        }else m_tileAccessibility[i]->setName(trText(QT_TRANSLATE_NOOP("BB10BrowserShell","Empty")));
    }
}
void BB10BrowserShell::updateAddressBar()
{
    if(!m_toolbar)return;
    const bool expanded=m_libraryVisible||m_homeVisible||m_addressExpanded||menuOpen();
    m_toolbar->setVisible(!m_libraryVisible && expanded && !m_selectingHome);
    m_compactBar->setVisible(!m_libraryVisible && !expanded);
    m_progress->setVisible(m_loadingNow);
    m_compactAddress->setVisible(!m_loadingNow);
    const QUrl url(m_currentAddress);
    QString caption=url.host();
    if(caption.startsWith(QLatin1String("www.")))caption.remove(0,4);
    if(!caption.isEmpty() && url.port()>0)caption+=QLatin1Char(':')+QString::number(url.port());
    if(caption.isEmpty())caption=m_currentAddress;
    if(caption.isEmpty())caption=m_address->hintText();
    if(m_incognito)caption=trText(QT_TRANSLATE_NOOP("BB10BrowserShell","Incognito Mode"))+QString::fromUtf8(" · ")+caption;
    m_compactAddress->setText(caption);
    m_compactAccessibility->setName(caption);
}
void BB10BrowserShell::expandAddressBar()
{
    if(!can(Navigate)||m_homeVisible)return;
    m_addressExpanded=true;
    updateAddressBar();
    setAddressText(m_currentAddress);
}
void BB10BrowserShell::activateCompactAddress(bb::cascades::A11yComponentActivationEvent* event)
{
    if(!event||!can(Navigate))return;
    event->consume();
    expandAddressBar();
}
void BB10BrowserShell::collapseAddressBar()
{
    if(m_homeVisible||menuOpen()||!m_addressExpanded)return;
    m_addressExpanded=false;
    m_addressEditing=false;
    m_addressEdited=false;
    updateAddressBar();
    setAddressText(m_currentAddress);
    updateGoButton();
}
bool BB10BrowserShell::toolbarFocused() const
{
    return m_toolbar->isVisible() && (m_addressEditing || m_addressWell->isFocused()
        || m_go->isFocused() || m_tabsButton->isFocused() || m_back->isFocused() || m_moreButton->isFocused());
}

void BB10BrowserShell::updateToolbarHighlight()
{
    Container* actions[]={m_tabsButton,m_back,m_addressWell,m_go,m_moreButton};
    for(Container* item:actions){
        const bool selected=(item!=m_addressWell || !m_addressEditing)
            && (item->isFocused() || item->navigation()->wantsHighlight());
        item->setBackground(Color::fromARGB(selected?ActiveBlue:Chrome));
        if(item==m_addressWell)m_addressSurface->setBackground(Color::fromARGB(selected?ActiveBlue:Field));
    }
}

void BB10BrowserShell::editTrackpad(bb::cascades::TrackpadEvent* event)
{
    if(!event || !m_addressEditing || !m_address->isFocused() || !m_go->isEnabled())return;
    if(event->trackpadEventType()==TrackpadEventType::Move && event->deltaX()>qAbs(event->deltaY()))
        m_go->requestFocus();
}

void BB10BrowserShell::deviceBack()
{
    if(menuOpen()){
        BB10ShellAction* origin=m_menu==1?m_tabsButton:m_moreButton;
        setMenu(0);
        if(origin->isVisible() && m_toolbar->isVisible())origin->requestFocus();
        return;
    }
    if(m_libraryVisible){
        emit libraryBackRequested();
        return;
    }
    if(!m_addressEditing)return;
    m_addressEditing=m_addressEdited=m_lastAddressFocus=false;
    m_addressWell->navigation()->setFocusPolicy(NavigationFocusPolicy::Focusable);
    m_addressWell->requestFocus();
    m_address->navigation()->setFocusPolicy(NavigationFocusPolicy::NotFocusable);
    setAddressText(m_currentAddress);
    updateGoButton();
}

void BB10BrowserShell::addressFocusChanged(bool focused)
{
    // The URL and Go are one editing session. Blur is also emitted when
    // focus moves between them or a tap starts on Go.
    if(focused){
        m_addressEditing=m_lastAddressFocus=m_addressExpanded=true;
        updateAddressBar();
    }
    updateGoButton();
}
void BB10BrowserShell::addressTextChanging(const QString&){if(m_address && m_address->isFocused() && !m_addressEdited){m_addressEdited=true;updateGoButton();}}
void BB10BrowserShell::webFocusChanged(bool focused){if(focused){m_lastAddressFocus=false;collapseAddressBar();}}
void BB10BrowserShell::setMenu(int menu)
{
    const bool wasOpen=m_menu!=0;
    if(!m_menu && menu)m_menuReturnAddress=m_lastAddressFocus;
    if(menu==1 && m_menu!=1)
        for(int i=0;i<m_tabInfo.size();++i)updateTabThumbnail(i);
    m_menu=menu;
    m_backShortcut->setEnabled(menu!=0 || m_addressEditing || m_libraryVisible);
    m_left->setVisible(menu==1);
    m_right->setVisible(menu==2);
    m_menuShade->setVisible(menu!=0);
    if(menu!=2)m_zoomControls->setVisible(false);
    updateAddressBar();
    if(wasOpen!=(menu!=0))emit menuChanged(menu!=0);
    if(menu)QTimer::singleShot(0,this,SLOT(focusOpenDrawer()));
}
void BB10BrowserShell::trackpadItem(bb::cascades::TrackpadEvent* event)
{
    if(!event || menuOpen() || m_libraryVisible)return;
    const TrackpadEventType::Type type=event->trackpadEventType();
    if(type==TrackpadEventType::Press)m_pressedItem=sender();
    else if(type==TrackpadEventType::Cancel)m_pressedItem=0;
    else if(type==TrackpadEventType::Release){
        bool fire=m_pressedItem==sender();
        m_pressedItem=0;
        if(!fire)return;
        if(sender()==m_addressPad && m_addressWell->isFocused() && m_address->isEnabled()){
            m_address->requestFocus();
            return;
        }
        if(m_homeVisible)
            for(int i=0;i<9;++i)
                if(sender()==m_tilePads[i] && m_tiles[i]->isFocused() && m_tiles[i]->isEnabled()){
                    activateTileIndex(i);
                    return;
                }
    }
}

void BB10BrowserShell::focusToolbarFromWeb(double fraction)
{
    if(menuOpen() || m_homeVisible || m_libraryVisible)return;
    expandAddressBar();
    if(fraction<0.16 || !m_addressWell->isEnabled())m_tabsButton->requestFocus();
    else if(fraction>0.84)m_moreButton->requestFocus();
    else if(fraction<0.26 && m_back->isEnabled())m_back->requestFocus();
    else m_addressWell->requestFocus();
}

void BB10BrowserShell::returnToLibraryDrawer(bool history)
{
    m_returnItem=history?m_history:m_bookmarks;
    setMenu(1);
}

void BB10BrowserShell::focusOpenDrawer()
{
    BB10ShellAction* target=m_returnItem;
    m_returnItem=0;
    if(!m_menu)return;
    if(m_menu==1 && target && target->isVisible() && target->isEnabled()){
        target->requestFocus();
        return;
    }
    BB10ShellAction* left[]={m_bookmarks,m_history,m_private,m_newTab};
    BB10ShellAction* right[]={m_homeAction,m_addBookmark,m_reload,m_mode,m_zoomAction,
                              m_settings,m_downloads,m_selectItems,m_forward};
    BB10ShellAction** actions=m_menu==1?left:right;
    const int count=m_menu==1?int(sizeof(left)/sizeof(*left)):int(sizeof(right)/sizeof(*right));
    for(int i=0;i<count;++i){
        if(!actions[i]->isVisible() || !actions[i]->isEnabled())continue;
        actions[i]->requestFocus();
        return;
    }
}

void BB10BrowserShell::alignRightMenu()
{
    // A short menu sits at the bottom. If large system text or extra page
    // actions fill the drawer, the spacer disappears and every row can scroll.
    const qreal gap=qMax(qreal(0), m_drawerFrame->layoutFrame().height()-m_actionFrame->layoutFrame().height()-2);
    if(m_rightMenuSpacer->preferredHeight()!=gap)m_rightMenuSpacer->setPreferredHeight(gap);
}
void BB10BrowserShell::closeMenus(bool restoreFocus){bool open=m_menu!=0;bool returnAddress=m_menuReturnAddress;setMenu(0);if(!open || !restoreFocus)return;if(returnAddress && m_address->isEnabled())m_address->requestFocus();else if(!m_homeVisible)emit restoreWebFocusRequested();}
void BB10BrowserShell::toggleLeftMenu(){if(m_menu==1)closeMenus(true);else setMenu(1);}
void BB10BrowserShell::toggleRightMenu(){if(m_menu==2)closeMenus(true);else setMenu(2);}
void BB10BrowserShell::dismissMenuFromPage(){closeMenus(true);}
void BB10BrowserShell::submitAddress(){if(!can(Navigate) || !m_address)return;QString text=m_address->text().trimmed();if(text.isEmpty())return;m_addressEditing=m_addressEdited=false;closeMenus(false);emit navigateRequested(text);collapseAddressBar();updateGoButton();}
void BB10BrowserShell::activateTileIndex(int index)
{
    if(!can(Navigate) || index<0 || index>=m_entries.size() || !m_tiles[index]->isEnabled())return;
    if(m_selectingHome && index<m_recentVisits.size()){
        const qint64 id=m_recentVisits.at(index).toMap().value("id").toLongLong();
        if(m_selectedVisits.contains(id))m_selectedVisits.remove(id);else m_selectedVisits.insert(id);
        refresh();return;
    }
    const QString url=m_entries.at(index).url.toString();closeMenus(false);emit navigateRequested(url);
}
void BB10BrowserShell::activateTile(){for(int i=0;i<9;++i)if(sender()==m_tileTaps[i]){activateTileIndex(i);return;}}
void BB10BrowserShell::activateAccessibleTile(A11yComponentActivationEvent* event){
    if(!event || event->type()!=A11yComponentActivationType::Default)return;
    for(int i=0;i<9;++i)if(sender()==m_tileActions[i]){
        if(can(Navigate) && i<m_entries.size() && m_tiles[i]->isEnabled()){event->consume();activateTileIndex(i);}return;
    }
}
void BB10BrowserShell::requestBack(){if(can(Back)){closeMenus(false);bool restore=!m_homeVisible;QPointer<BB10BrowserShell> self(this);emit backRequested();if(self && restore && !self->m_homeVisible)emit self->restoreWebFocusRequested();}}
void BB10BrowserShell::requestForward(){if(can(Forward)){closeMenus(false);bool restore=!m_homeVisible;QPointer<BB10BrowserShell> self(this);emit forwardRequested();if(self && restore && !self->m_homeVisible)emit self->restoreWebFocusRequested();}}
void BB10BrowserShell::requestReload(){if(can(Reload)){closeMenus(false);bool restore=!m_homeVisible;QPointer<BB10BrowserShell> self(this);emit reloadRequested();if(self && restore && !self->m_homeVisible)emit self->restoreWebFocusRequested();}}
void BB10BrowserShell::requestDesktop(){if(can(DesktopMode)){closeMenus(false);bool restore=!m_homeVisible;QPointer<BB10BrowserShell> self(this);emit desktopModeRequested(!m_desktop);if(self && restore && !self->m_homeVisible)emit self->restoreWebFocusRequested();}}
void BB10BrowserShell::requestHome(){if(can(Home)){closeMenus(false);emit homeRequested();}}
void BB10BrowserShell::requestBookmarks(){if(can(Bookmarks)){closeMenus(false);emit bookmarksRequested();}}
void BB10BrowserShell::requestAddBookmark(){if(can(Bookmarks) && !m_homeVisible){closeMenus(true);emit addBookmarkRequested();}}
void BB10BrowserShell::setLibraryPanel(Container* panel)
{
    if(!m_page || !panel || panel->parent() || !m_body)return;
    /* The list covers the web surface while the two drawers remain above the list. */
    panel->setHorizontalAlignment(HorizontalAlignment::Fill);panel->setVerticalAlignment(VerticalAlignment::Fill);
    m_body->insert(m_body->indexOf(m_pinchLayer)+1,panel);
}
void BB10BrowserShell::requestHistory(){if(can(History)){closeMenus(false);emit historyRequested();}}
void BB10BrowserShell::requestPrivate(){if(can(PrivateBrowse)){closeMenus(false);emit privateBrowseRequested();}}
void BB10BrowserShell::requestNewTab(){if(can(NewTab)){closeMenus(false);emit newTabRequested();}}
void BB10BrowserShell::setTabs(const QList<BB10TabInfo>& tabs)
{
    if(!m_page)return;
    m_tabInfo=tabs.mid(0,MaxTabs);
    m_tabsButton->setText(trText(QT_TRANSLATE_NOOP("BB10BrowserShell","Tabs (%1)")).arg(m_tabInfo.size()));
    for(int i=0;i<MaxTabs;++i){
        const bool used=i<m_tabInfo.size();
        if(m_tabRows[i]->isVisible()!=used)m_tabRows[i]->setVisible(used);
        if(used)updateTabRow(i);
    }
}
void BB10BrowserShell::updateTabRow(int index)
{
    const BB10TabInfo& tab=m_tabInfo.at(index);
    QString title=tab.title.simplified();
    if(title.isEmpty())title=tab.address.isEmpty()?trText(QT_TRANSLATE_NOOP("BB10BrowserShell","New Tab")):tab.address;
    m_tabOpen[index]->setText(title,tab.address);
    m_tabOpen[index]->setActive(tab.active);
    m_tabRows[index]->setBackground(Color::fromARGB(tab.active?ActiveBlue:Drawer));
    if(m_menu==1)updateTabThumbnail(index);
}
void BB10BrowserShell::updateTabThumbnail(int index)
{
    const QUrl url(m_tabInfo.at(index).address);
    QByteArray thumbnail;
    if(!m_incognito && url.isValid()&&!url.host().isEmpty()){
        const QByteArray key=homeThumbnailKey(url);
        for(int i=0;i<m_entries.size();++i){
            if(homeThumbnailKey(m_entries.at(i).url)!=key)continue;
            thumbnail=m_entries.at(i).thumbnail;
            break;
        }
    }
    m_tabOpen[index]->setThumbnail(thumbnail);
}
void BB10BrowserShell::tabOpenClicked(){for(int i=0;i<m_tabInfo.size();++i)if(sender()==m_tabOpen[i]){closeMenus(false);emit tabSelected(i);return;}}
void BB10BrowserShell::tabCloseClicked(){for(int i=0;i<m_tabInfo.size();++i)if(sender()==m_tabClose[i]){emit tabCloseRequested(i);return;}}
void BB10BrowserShell::requestSettings(){if(can(Settings)){closeMenus(false);emit settingsRequested();}}
void BB10BrowserShell::requestDownloads(){if(can(Downloads)){closeMenus(false);emit downloadsRequested();}}
void BB10BrowserShell::setLibraryVisible(bool visible)
{
    if(m_libraryVisible==visible)return;
    m_libraryVisible=visible;m_selectingHome=false;m_selectedVisits.clear();
    m_view->setVisible(!visible && !m_homeVisible);refresh();
    emit webVisibilityRequested(!visible && !m_homeVisible);
}
void BB10BrowserShell::requestSelectItems()
{
    if(!can(SelectItems))return;
    closeMenus(false);
    if(m_libraryVisible){emit selectItemsRequested();return;}
    if(!m_homeVisible || incognito() || m_recentVisits.isEmpty())return;
    m_selectingHome=true;m_selectedVisits.clear();refresh();
}
void BB10BrowserShell::cancelHomeSelection(){m_selectedVisits.clear();m_selectingHome=false;refresh();}
void BB10BrowserShell::deleteHomeSelection()
{
    if(!m_selectingHome || m_selectedVisits.isEmpty())return;
    QVariantList records;
    foreach(const QVariant& visit,m_recentVisits)
        if(m_selectedVisits.contains(visit.toMap().value("id").toLongLong()))records.append(visit);
    emit removeHomeRecordsRequested(records);
}
