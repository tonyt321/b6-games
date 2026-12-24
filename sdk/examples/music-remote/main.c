// A second, independently loadable app using the same menus and music services.
#include "b6_app.h"

int b6_event(const b6_event_t *e)
{
    static int row;
    if (e->key==B6_LEAVE) return B6_CLOSE;
    int move=e->delta+(e->key==B6_NEXT)-(e->key==B6_PREVIOUS);
    int volume=e->service(B6_VOLUME,0);
    if (row==1 && !e->delta && move) volume=e->service(B6_SET_VOLUME,volume+move);
    else {
        row+=move;
        if (row<0) row=0;
        if (row>3) row=3;
    }
    int playing=e->service(B6_IS_PLAYING,0),paused=e->service(B6_IS_PAUSED,0);
    if (e->key==B6_CENTER && row==3) return e->open("Audius");
    if (e->key==B6_CENTER && row==2 && playing) return B6_SHOW_PLAYER;
    if (playing && (e->key==B6_PLAY || (e->key==B6_CENTER && !row)))
        paused=e->service(B6_SET_PAUSE,!paused);
    static char level[]="Volume   000%    Prev / Next";
    level[9]=volume==100?'1':' ';
    level[10]=volume>=10?'0'+volume/10%10:' ';
    level[11]='0'+volume%10;
    const char *items[]={!playing?"No song playing":paused?"Resume":"Pause",level,"Now Playing","Audius"};
    e->list(items,4,row);
    return 0;
}
