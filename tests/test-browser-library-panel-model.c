#include "browser-library-panel-model.h"
#include <sqlite3.h>
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x); return 1; } } while (0)
int main(int argc, char **argv)
{
    BB10BrowserStore *store = 0; BB10LibraryPanelModel *panel;
    BB10LibrarySnapshot *snapshot = 0, *old = 0; BB10LibraryPanelInfo info, before;
    BB10StoreResult store_error; BB10LibraryKind kind; int64_t time; uint64_t a, b;
    char url[200], title[200], inserted[100]; sqlite3 *lock = 0; int i;
    CHECK(argc == 2 && bb10_store_open(argv[1], &store) == BB10_STORE_OK);
    for(i=0;i<12;++i){
        snprintf(inserted,sizeof(inserted),"https://panel.invalid/%02d",i);
        CHECK(bb10_store_bookmark_put(store, inserted, "Sample", i) == BB10_STORE_OK);
    }
    CHECK(bb10_store_visit(store,"https://private.invalid/","Private",1,1) == BB10_STORE_OK);
    CHECK(!bb10_library_panel_new(0));panel=bb10_library_panel_new(1001);CHECK(panel);
    a=bb10_library_panel_begin(panel,BB10_LIBRARY_BOOKMARKS);CHECK(a);
    CHECK(bb10_library_snapshot_load(store,BB10_LIBRARY_BOOKMARKS,20,&old,&store_error)==BB10_LIBRARY_OK);
    b=bb10_library_panel_begin(panel,BB10_LIBRARY_HISTORY);CHECK(b>a);
    CHECK(bb10_library_panel_complete(panel,1001,a,BB10_LIBRARY_BOOKMARKS,BB10_LIBRARY_OK,BB10_STORE_OK,old)==BB10_LIBRARY_STALE);
    old=0;info=bb10_library_panel_info(panel);CHECK(info.ticket==b && info.state==BB10_LIBRARY_LOADING);
    CHECK(bb10_library_snapshot_load(store,BB10_LIBRARY_HISTORY,20,&snapshot,&store_error)==BB10_LIBRARY_OK);
    CHECK(bb10_library_panel_complete(panel,1001,b,BB10_LIBRARY_HISTORY,BB10_LIBRARY_OK,BB10_STORE_OK,snapshot)==BB10_LIBRARY_OK);
    snapshot=0;info=bb10_library_panel_info(panel);CHECK(info.state==BB10_LIBRARY_READY && info.rows==0 && !info.can_next);

    a=bb10_library_panel_begin(panel,BB10_LIBRARY_BOOKMARKS);CHECK(a>b);
    CHECK(bb10_library_snapshot_load(store,BB10_LIBRARY_BOOKMARKS,20,&snapshot,&store_error)==BB10_LIBRARY_OK);
    CHECK(bb10_library_panel_complete(panel,1001,a,BB10_LIBRARY_BOOKMARKS,BB10_LIBRARY_OK,BB10_STORE_OK,snapshot)==BB10_LIBRARY_OK);
    snapshot=0;info=bb10_library_panel_info(panel);
    CHECK(info.page==0 && info.rows==5 && !info.can_previous && info.can_next);
    before=info;
    CHECK(bb10_library_snapshot_load(store,BB10_LIBRARY_BOOKMARKS,20,&snapshot,&store_error)==BB10_LIBRARY_OK);
    CHECK(bb10_library_panel_complete(panel,1001,a,BB10_LIBRARY_BOOKMARKS,BB10_LIBRARY_OK,BB10_STORE_OK,snapshot)==BB10_LIBRARY_STALE);
    snapshot=0;info=bb10_library_panel_info(panel);
    CHECK(info.revision==before.revision && info.page==0 && info.rows==5);
    CHECK(bb10_library_panel_copy_row(panel,1001,a,info.revision,0,url,sizeof(url),title,sizeof(title),&time,&kind)==BB10_LIBRARY_OK);
    CHECK(!strcmp(url,"https://panel.invalid/11") && time==11 && kind==BB10_LIBRARY_BOOKMARKS);
    CHECK(!bb10_library_panel_move(panel,1002,a,info.revision,1));
    before=info;CHECK(bb10_library_panel_move(panel,1001,a,info.revision,1));
    CHECK(!bb10_library_panel_move(panel,1001,a,before.revision,1));
    CHECK(bb10_library_panel_copy_row(panel,1001,a,before.revision,0,url,sizeof(url),title,sizeof(title),&time,&kind)==BB10_LIBRARY_STALE);
    info=bb10_library_panel_info(panel);CHECK(info.page==1 && info.rows==5 && info.can_previous && info.can_next);
    CHECK(bb10_library_panel_copy_row(panel,1001,a,info.revision,0,url,sizeof(url),title,sizeof(title),&time,&kind)==BB10_LIBRARY_OK);
    CHECK(!strcmp(url,"https://panel.invalid/06"));
    CHECK(bb10_library_panel_move(panel,1001,a,info.revision,1));
    info=bb10_library_panel_info(panel);CHECK(info.page==2 && info.rows==2 && info.can_previous && !info.can_next);
    CHECK(!bb10_library_panel_move(panel,1001,a,info.revision,1));
    CHECK(bb10_library_panel_copy_row(panel,1001,a,info.revision,1,url,sizeof(url),title,sizeof(title),&time,&kind)==BB10_LIBRARY_OK);
    CHECK(!strcmp(url,"https://panel.invalid/00"));
    CHECK(bb10_store_bookmark_remove(store,url)==BB10_STORE_OK);
    /* Mutation is not optimistic: old snapshot stays until a fresh request. */
    CHECK(bb10_library_panel_info(panel).rows==2);
    b=bb10_library_panel_begin(panel,BB10_LIBRARY_BOOKMARKS);CHECK(b>a);
    CHECK(bb10_library_panel_copy_row(panel,1001,a,info.revision,1,url,sizeof(url),title,sizeof(title),&time,&kind)==BB10_LIBRARY_STALE);
    CHECK(bb10_library_snapshot_load(store,BB10_LIBRARY_BOOKMARKS,20,&snapshot,&store_error)==BB10_LIBRARY_OK);
    CHECK(bb10_library_panel_complete(panel,1001,b,BB10_LIBRARY_BOOKMARKS,BB10_LIBRARY_OK,BB10_STORE_OK,snapshot)==BB10_LIBRARY_OK);
    snapshot=0;info=bb10_library_panel_info(panel);CHECK(info.page==0 && info.rows==5 && info.can_next);
    CHECK(bb10_library_panel_move(panel,1001,b,info.revision,1));info=bb10_library_panel_info(panel);
    CHECK(bb10_library_panel_move(panel,1001,b,info.revision,1));info=bb10_library_panel_info(panel);
    CHECK(info.page==2 && info.rows==1 && !info.can_next);
    CHECK(bb10_library_panel_move(panel,1001,b,info.revision,-1));info=bb10_library_panel_info(panel);
    CHECK(info.page==1 && info.rows==5);
    CHECK(!bb10_library_panel_move(panel,1001,b,info.revision,0));
    a=bb10_library_panel_begin(panel,BB10_LIBRARY_BOOKMARKS);CHECK(a>b);
    CHECK(sqlite3_open(argv[1],&lock)==SQLITE_OK && sqlite3_exec(lock,"BEGIN EXCLUSIVE",0,0,0)==SQLITE_OK);
    CHECK(bb10_library_snapshot_load(store,BB10_LIBRARY_BOOKMARKS,20,&snapshot,&store_error)==BB10_LIBRARY_STORE_ERROR && !snapshot);
    CHECK(bb10_library_panel_complete(panel,1001,a,BB10_LIBRARY_BOOKMARKS,BB10_LIBRARY_STORE_ERROR,store_error,0)==BB10_LIBRARY_STORE_ERROR);
    info=bb10_library_panel_info(panel);CHECK(info.state==BB10_LIBRARY_ERROR && info.rows==0);
    CHECK(bb10_library_panel_error(panel,&store_error)==BB10_LIBRARY_STORE_ERROR && store_error==BB10_STORE_SQL);
    CHECK(sqlite3_exec(lock,"ROLLBACK",0,0,0)==SQLITE_OK && sqlite3_close(lock)==SQLITE_OK);
    a=bb10_library_panel_begin(panel,BB10_LIBRARY_BOOKMARKS);CHECK(a);
    CHECK(bb10_library_snapshot_load(store,BB10_LIBRARY_BOOKMARKS,20,&snapshot,&store_error)==BB10_LIBRARY_OK);
    bb10_library_panel_close(panel);
    CHECK(bb10_library_panel_complete(panel,1001,a,BB10_LIBRARY_BOOKMARKS,BB10_LIBRARY_OK,BB10_STORE_OK,snapshot)==BB10_LIBRARY_STALE);
    snapshot=0;CHECK(bb10_library_panel_info(panel).state==BB10_LIBRARY_CLOSED);
    bb10_library_panel_free(panel);bb10_store_close(store);
    puts("PASS panel model: pagination, copied row actions, stale clicks, refresh, empty and errors");return 0;
}
