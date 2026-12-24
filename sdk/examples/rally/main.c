// A pocket paddle game. Wheel moves the paddle, Center pauses the ball.
// Play controls the player's existing song. No screen or audio task of our own.
#include "b6_app.h"
#include "score.h"

enum { WIDTH=320, HEIGHT=220, FLOOR=195, HALF=31, R=5 };
static int bat=160,x=118,y=157,vx=2,vy=-3,score,best,paused;
static int saved;
static uint32_t due;
static uint16_t tile[WIDTH*6];

static uint16_t pixel(int i,int j)
{
    if (j<31) {
        if (number(i-18,j-8,score)) return 0xffff;
        if (number(i-281,j-8,best)) return 0x7e1f;
        if (paused && j>=8 && j<23 && ((i>=153 && i<158) || (i>=162 && i<167))) return 0xff65;
        if (!paused && j>=14 && j<17 && i>=70 && i<250 && (i-70)%18<14)
            return (i-70)/18<score%10?0x67fd:0x228e;
        return 0x08e7;
    }
    if (j==31 || j==32 || i<2 || i>=318) return 0x3435;
    int dx=i-x,dy=j-y,d=dx*dx+dy*dy;
    if (d<=R*R) return dy<-1?0xfffb:0xff05;
    if (d<=(R+2)*(R+2)) return 0x826b;
    if (j>=FLOOR && j<FLOOR+9) {
        int a=i-bat;
        if (a<0) a=-a;
        int b=j-FLOOR-4;
        if (a<=HALF-4 || (a-HALF+4)*(a-HALF+4)+b*b<=16) return b<-1?0xffff:b<2?0x67fd:0x155c;
    }
    if (j==112 && (i%12)<6) return 0x234f;
    if (i%20==0 && j%20==0) return 0x2390;
    return 0x094a+((j-31)/32)*0x21;
}

static void paint(const b6_event_t *e,int left,int top,int right,int bottom,int last)
{
    if (left<0) left=0;
    if (right>WIDTH) right=WIDTH;
    int w=right-left;
    for (int j=top;j<bottom;) {
        int h=(int)(sizeof(tile)/sizeof(*tile))/w;
        if (h>bottom-j) h=bottom-j;
        unsigned k=0;
        for (int b=j;b<j+h;b++)
            for (int i=left;i<right;i++) tile[k++]=pixel(i,b);
        j+=h;
        e->draw(left,j-h,w,h,tile,last && j==bottom);
    }
}

int b6_event(const b6_event_t *e)
{
    if (e->key==B6_LEAVE) {
        if (best>saved) e->save("best",&best,sizeof(best));
        return B6_CLOSE;
    }
    if (!due) {
        if (e->load("best",&best,sizeof(best))!=sizeof(best) || (unsigned)best>99) best=0;
        saved=best;
        e->service(B6_WHEEL_UNIT,1);
        paint(e,0,0,WIDTH,HEIGHT,1);
        due=e->ms+33;
        return 33;
    }
    if (e->key==B6_PLAY) e->service(B6_SET_PAUSE,!e->service(B6_IS_PAUSED,0));
    if (e->key==B6_CENTER || e->key==B6_HOLD_CENTER) {
        paused=!paused;
        e->service(B6_GAME_FRAME,0);
        paint(e,0,0,WIDTH,31,1);
        due=e->ms+33;
    }
    if (paused) return 0;
    int before=bat,ox=x,oy=y,old_score=score;
    bat+=e->delta*4+14*((e->key==B6_NEXT)-(e->key==B6_PREVIOUS));
    if (bat<HALF+2) bat=HALF+2;
    if (bat>WIDTH-HALF-2) bat=WIDTH-HALF-2;
    int step=(int32_t)(e->ms-due)>=0;
    if (step) {
        due+=33;
        if ((int32_t)(e->ms-due)>=0) due=e->ms+33;
        x+=vx;
        y+=vy;
        if (x<=8 || x>=311) { x=x<=8?8:311; vx=-vx; }
        if (y<=40) { y=40; vy=-vy; }
        if (vy>0 && y>=FLOOR-R && oy<FLOOR-R && x>=bat-HALF-R && x<=bat+HALF+R) {
            if (score<99) ++score;
            if (score>best) best=score;
            vy=score>=5?-4:-3;
            vx=(x-bat)/8;
            if (!vx) vx=x<bat?-1:1;
            y=FLOOR-R;
        }
        if (y>=HEIGHT-7) { score=0; x=bat; y=FLOOR-12; vy=-3; vx=bat<160?2:-2; }
    }
    if (score!=old_score) paint(e,0,0,WIDTH,31,0);
    if (before!=bat) paint(e,(before<bat?before:bat)-HALF,FLOOR,(before>bat?before:bat)+HALF+1,FLOOR+9,!step);
    if (step) {
        paint(e,ox-7,oy-7,ox+8,oy+8,0);
        paint(e,x-7,y-7,x+8,y+8,1);
        e->service(B6_GAME_FRAME,30);
    }
    return (int32_t)(due-e->ms);
}
