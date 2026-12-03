/* Send one key only to an explicitly selected diagnostic application window. */
#include <X11/Xlib.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
int main(int argc,char **argv){
    if(argc<3||argc>4){fprintf(stderr,"usage: xkey WINDOW KEYSYM [STATE]\n");return 2;}
    Display *display=XOpenDisplay(NULL);if(!display)return 1;
    Window window=strtoul(argv[1],NULL,0);KeySym key=XStringToKeysym(argv[2]);
    KeyCode code=XKeysymToKeycode(display,key);if(!window||!code)return 2;
    XEvent event;memset(&event,0,sizeof event);event.xkey.display=display;
    event.xkey.window=window;event.xkey.root=DefaultRootWindow(display);
    event.xkey.same_screen=True;event.xkey.keycode=code;
    event.xkey.state=argc==4?strtoul(argv[3],NULL,0):0;
    event.xkey.type=KeyPress;int ok=XSendEvent(display,window,False,KeyPressMask,&event);
    event.xkey.type=KeyRelease;ok&=XSendEvent(display,window,False,KeyReleaseMask,&event);
    XSync(display,False);XCloseDisplay(display);return ok?0:1;
}
