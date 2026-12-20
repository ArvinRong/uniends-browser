#include <assert.h>
#include <stdio.h>
#include "../src/bb10-trackpad.h"
#include "../src/bb10-layout-zoom.h"

static double stroke(int interval)
{
    BB10Trackpad p = {0};
    double travel = 0;
    bb10_pointer_reset_speed(&p,100);
    for(int i=1;i<=12;++i)
        travel += 6 * bb10_pointer_gain(&p,6,0,100+i*interval);
    return travel;
}

static double edge_stroke(int interval, int direction, int horizontal)
{
    BB10Trackpad pad = {0};
    bb10_pointer_bounds(&pad,720,686);
    if (horizontal) pad.x = direction>0 ? 719 : 0;
    else pad.y = direction>0 ? 685 : 0;
    double travel=0,dx,dy;
    bb10_pointer_reset_speed(&pad,100);
    for(int i=1;i<=12;++i){
        bb10_trackpad_motion(&pad,720,686,horizontal?6*direction:0,
                             horizontal?0:6*direction,100+i*interval,&dx,&dy);
        assert((horizontal?dy:dx)==0);
        travel+=direction*(horizontal?dx:dy);
    }
    // A reversal goes straight back into the document at unit gain.
    double x=pad.x,y=pad.y;
    bb10_trackpad_motion(&pad,720,686,horizontal?-direction:0,
                         horizontal?0:-direction,101+12*interval,&dx,&dy);
    assert(!dx && !dy && (horizontal?x-pad.x:y-pad.y)==direction);
    bb10_pointer_reset_speed(&pad,0);
    bb10_trackpad_motion(&pad,720,686,horizontal?2*direction:0,
                         horizontal?0:2*direction,110+12*interval,&dx,&dy);
    assert((horizontal?dx:dy)==direction);
    return travel;
}

static void test_page_press(void)
{
    BB10PadPagePress tap={0}, drag={0}, text={0}, late={0}, timeout={0};
    assert(bb10_pad_page_press(&tap,330,0,0,0,-1)==PadLookup);
    assert(bb10_pad_page_press(&tap,450,0,0,1,1)==PadClick);
    assert(bb10_pad_page_press(&drag,20,5,0,0,-1)==PadWait);
    assert(bb10_pad_page_press(&drag,35,8,1,0,-1)==PadDrag);
    text.onText=1;
    assert(bb10_pad_page_press(&text,80,24,6,0,-1)==PadWait);
    assert(bb10_pad_page_press(&text,335,0,0,0,-1)==PadLookup);
    assert(bb10_pad_page_press(&text,495,-40,20,0,1)==PadWait);
    assert(bb10_pad_page_press(&text,502,0,0,0,1)==PadSelectWord);
    assert(!text.released);
    assert(bb10_pad_page_press(&late,550,0,0,1,-1)==PadLookup);
    assert(bb10_pad_page_press(&late,600,0,0,0,-1)==PadWait);
    assert(bb10_pad_page_press(&late,650,0,0,0,1)==PadSelectWord);
    assert(late.released);
    assert(bb10_pad_page_press(&timeout,350,0,0,0,-1)==PadLookup);
    assert(bb10_pad_page_press(&timeout,1250,0,0,1,-1)==PadDiscard);
    puts("PASS tap, drag, text hold, delayed lookup, timeout");
}

int main(void)
{
    test_page_press();
    assert(BB10_DEFAULT_PAGE_ZOOM_PERCENT==120);
    assert(bb10_layout_zoom(0,720,120)==1.2);
    assert(bb10_layout_zoom(0,768,100)==1.0);
    assert(bb10_layout_zoom(1,0,120)==bb10_layout_zoom(1,720,120));
    const int widths[]={720,768,1440,1536};
    for(unsigned i=0;i<sizeof(widths)/sizeof(widths[0]);++i){
        int width=widths[i];
        assert(width/bb10_base_layout_scale(1,width)==1536);
        assert(width/bb10_layout_zoom(1,width,100)==1536);
        assert(width/bb10_layout_zoom(1,width,120)==1280);
        assert(width/bb10_layout_zoom(1,width,150)==1024);
        for(int percent=50;percent<=200;percent+=10){
            double cssWidth=width/bb10_layout_zoom(1,width,percent);
            double error=cssWidth-153600.0/percent;
            assert(error>-0.00001 && error<0.00001);
        }
    }
    // ForeignWindowControl forwards only touch on a trackpad device,
    // even on a fresh first contact with no prior trackpad events.
    enum { keyboard=1, joystick=4, touch=8 };
    assert(bb10_web_input_mask(1,1,keyboard,touch)==touch);
    assert(bb10_web_input_mask(1,0,keyboard,touch)==0);
    assert(bb10_web_input_mask(0,1,keyboard,touch)==(keyboard|touch));
    assert(bb10_web_input_mask(0,0,keyboard,touch)==keyboard);
    assert(!(bb10_web_input_mask(1,1,keyboard,touch)&joystick));
    BB10PadMotion motion = {0};
    assert(!bb10_pad_accept_motion(&motion,2,0,0,100));
    assert(bb10_pad_accept_motion(&motion,1,4,0,101));
    assert(!bb10_pad_accept_motion(&motion,2,4,0,102));
    assert(!bb10_pad_accept_motion(&motion,1,0,0,121));
    assert(bb10_pad_accept_motion(&motion,2,0,-2,128));
    assert(bb10_pad_accept_motion(&motion,2,0,2,130));
    assert(!bb10_pad_accept_motion(&motion,1,0,2,130));
    const double slow = stroke(40), medium = stroke(12), fast = stroke(5);
    assert(slow == 72 && medium > slow && fast > medium && fast <= 72 * 2.61);
    printf("Equal 72px strokes: slow %.1f, medium %.1f, fast %.1f\n",slow,medium,fast);
    for(int dir=-1;dir<=1;dir+=2){
        for(int horizontal=0;horizontal<=1;++horizontal){
            double a=edge_stroke(40,dir,horizontal), b=edge_stroke(12,dir,horizontal);
            double c=edge_stroke(5,dir,horizontal);
            assert(a==72 && b>a && c>b && c<=72*8);
            assert(c>fast*1.8);
            printf("Edge %c%+d: slow %.1f, medium %.1f, fast %.1f px\n",
                   horizontal?'X':'Y',dir,a,b,c);
        }
    }
    // One accelerated sample crosses the boundary. Only overflow scrolls.
    BB10Trackpad crossing={0};
    bb10_pointer_bounds(&crossing,720,686);
    crossing.y=681;
    bb10_pointer_reset_speed(&crossing,100);
    double sx,sy;
    bb10_trackpad_motion(&crossing,720,686,0,24,112,&sx,&sy);
    assert(!sx && crossing.y==685 && sy>20 && sy<=24*8-4);
    // Coalesced events sharing a timestamp add distance, not elapsed time.
    BB10Trackpad batch={0};
    batch.y=685;
    bb10_pointer_reset_speed(&batch,100);
    bb10_trackpad_motion(&batch,720,686,0,2,100,&sx,&sy);
    assert(sy==2);
    bb10_trackpad_motion(&batch,720,686,0,6,100,&sx,&sy);
    assert(sy>6 && sy<=48);
    bb10_trackpad_motion(&batch,720,686,0,48,100,&sx,&sy);
    assert(sy==48*8);
    bb10_trackpad_motion(&batch,720,686,0,2,300,&sx,&sy);
    assert(sy==2);
    assert(bb10_pointer_press(&crossing,686));
    bb10_trackpad_motion(&crossing,720,686,0,24,120,&sx,&sy);
    assert(!sx && !sy);
    BB10Trackpad speed = {0};
    bb10_pointer_reset_speed(&speed,100);
    assert(bb10_pointer_gain(&speed,18,0,110)>1);
    assert(bb10_pointer_gain(&speed,-2,0,120)==1);
    assert(bb10_pointer_gain(&speed,-18,0,130)>1);
    assert(bb10_pointer_gain(&speed,-1,0,210)==1);
    speed.pressed=1;
    assert(bb10_pointer_gain(&speed,-18,0,220)==1);
    BB10Trackpad p = {0};
    double dx, dy;
    bb10_pointer_bounds(&p, 720, 686);
    assert(p.x == 359.5 && p.y == 342.5);
    bb10_pointer_move(&p,720,686,0.5,0.5,&dx,&dy);
    assert(p.x == 360 && p.y == 343 && !dx && !dy);
    bb10_pointer_move(&p,720,686,800,350,&dx,&dy);
    assert(p.x == 719 && p.y == 685 && dx == 441 && dy == 8);
    for (int i=0;i<10;++i) {
        bb10_pointer_move(&p,720,686,1,7,&dx,&dy);
        assert(!p.toolbarPress && dx == 1 && dy == 7);
    }
    assert(bb10_pointer_press(&p,686) && !p.pressed);
    bb10_pointer_move(&p,720,686,-2,-3,&dx,&dy);
    assert(p.x == 719 && p.y == 685 && !dx && !dy);
    p.toolbarPress = 0;
    bb10_pointer_move(&p,720,686,12,9,&dx,&dy);
    assert(dx == 12 && dy == 9);
    bb10_pointer_bounds(&p,320,400);
    assert(p.x == 319 && p.y == 399);
    bb10_pointer_move(&p,320,400,-400,-410,&dx,&dy);
    assert(p.x == 0 && p.y == 0 && dx == -81 && dy == -11);
    bb10_pointer_move(&p,320,400,4,398,&dx,&dy);
    assert(p.x == 4 && p.y == 398 && !dx && !dy);
    assert(!bb10_pointer_press(&p,400) && p.pressed);
    bb10_pointer_move(&p,320,400,400,11,&dx,&dy);
    assert(!p.toolbarPress && !dx && !dy);
    puts("PASS trackpad pixel mapping, horizontal and vertical edge pan, bottom click and drag");
    return 0;
}
