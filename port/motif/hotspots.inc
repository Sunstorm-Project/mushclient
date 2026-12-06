// X11 delivers button releases outside the widget through its implicit pointer grab.
class MiniPointer {
    using Window=mushworld::CMiniWindow;
    using Spot=mushworld::CHotspot;
    using Doc=mushworld::WorldOptions;
    using Point=mushworld::MiniPoint;
    struct Hit {string window,spot;};
    Hit previous,pressed,lastClick;
    unsigned button=0,lastButton=0;
    Time lastTime=0;
    Point lastClickPoint;
    Point point,lastMotion;
    bool havePoint=false;
    unsigned modifiers=0;

    static Window *lookup(Doc &doc,const Hit &hit) {
        auto it=doc.m_MiniWindows.find(hit.window);
        return it==doc.m_MiniWindows.end()?nullptr:it->second;
    }
    static bool contains(const mushworld::MiniRect &r,Point p) {
        return p.x>=r.left && p.x<r.right && p.y>=r.top && p.y<r.bottom;
    }
    Hit hitTest(Doc &doc) const {
        for(auto it=doc.m_MiniWindowsOrder.rbegin();it!=doc.m_MiniWindowsOrder.rend();++it) {
            auto &mw=*it->second;
            if(!mw.m_bShow || mw.m_bTemporarilyHide ||
               (mw.m_iFlags&(MINIWINDOW_DRAW_UNDERNEATH|MINIWINDOW_IGNORE_MOUSE)) || !contains(mw.m_rect,point)) continue;
            Point local(point.x-mw.m_rect.left,point.y-mw.m_rect.top);
            for(auto &item:mw.m_Hotspots)
                if(contains(item.second->m_rect,local)) return {it->first,item.first};
            return {it->first,{}};
        }
        return {};
    }
    void position(Window &mw) {
        mw.m_last_mouseposition={point.x-mw.m_rect.left,point.y-mw.m_rect.top};
        ++mw.m_last_mouse_update;
    }
    void send(Doc &doc,const Hit &hit,string Spot::*routine,mushworld::DISPID Spot::*dispatch,long flags=0) {
        Window *mw=lookup(doc,hit);
        if(!mw || hit.spot.empty()) return;
        auto it=mw->m_Hotspots.find(hit.spot);
        if(it==mw->m_Hotspots.end()) return;
        bool saved=mw->m_bExecutingScript;
        mw->m_bExecutingScript=true;
        struct Restore {bool &field,old; ~Restore(){field=old;}} restore{mw->m_bExecutingScript,saved};
        doc.SendHotspotEvent(it->second->*dispatch,mw->m_sCallbackPlugin,it->second->*routine,hit.spot,flags|modifiers);
    }
    void cancelHover(Doc &doc) {
        Hit old=previous;
        previous={};
        if(auto *mw=lookup(doc,old)) {
            if(mw->m_sMouseOverHotspot!=old.spot) return;
            mw->m_sMouseOverHotspot.clear();
            send(doc,old,&Spot::m_sCancelMouseOver,&Spot::m_dispid_CancelMouseOver);
        }
    }
    void motion(Doc &doc,bool trackHotspots=true) {
        Hit hit=hitTest(doc);
        Window *mw=lookup(doc,hit);
        if(mw) position(*mw);
        lastMotion=point;
        doc.SendToAllPluginCallbacks(mushworld::ON_PLUGIN_MOUSE_MOVED,point.x,point.y,hit.window,false,false);
        if(!trackHotspots)return;
        if(button) {
            if(auto *origin=lookup(doc,pressed)) {
                origin->m_client_mouseposition=point;
                if(origin->m_sMouseDownHotspot==pressed.spot)
                    send(doc,pressed,&Spot::m_sMoveCallback,&Spot::m_dispid_MoveCallback,origin->m_FlagsOnMouseDown);
            }
            return;
        }
        hit=hitTest(doc); mw=lookup(doc,hit);
        if(previous.window!=hit.window || previous.spot!=hit.spot ||
           (mw && mw->m_sMouseOverHotspot!=hit.spot)) {
            if(previous.window!=hit.window)
                if(auto *old=lookup(doc,previous)) position(*old);
            cancelHover(doc);
            previous=hit;
            if((mw=lookup(doc,hit))) {
                mw->m_sMouseOverHotspot=hit.spot;
                send(doc,hit,&Spot::m_sMouseOver,&Spot::m_dispid_MouseOver);
            }
        } else if(mw) {
            auto it=mw->m_Hotspots.find(hit.spot);
            if(it!=mw->m_Hotspots.end() && (it->second->m_Flags&1))
                send(doc,hit,&Spot::m_sMouseOver,&Spot::m_dispid_MouseOver,MW_MOUSE_NOT_FIRST);
        }
    }
public:
    Point lastMousePosition() const {return lastMotion;}
    void textDrag(Doc &doc,const XMotionEvent &event) {
        point={event.x,event.y};
        motion(doc,false);
    }
    const Spot *hover(Doc &doc) const {
        if(!havePoint || button) return nullptr;
        auto hit=hitTest(doc);
        auto *mw=lookup(doc,hit);
        if(!mw || hit.spot.empty()) return nullptr;
        auto it=mw->m_Hotspots.find(hit.spot);
        return it==mw->m_Hotspots.end()?nullptr:it->second;
    }
    void added(Doc &doc,Window &mw,const char *id) {
        if(!havePoint || button) return;
        auto hit=hitTest(doc);
        if(lookup(doc,hit)==&mw && hit.spot==id) motion(doc);
    }
    bool event(Doc &doc,const XEvent &e,int multiClickTime) {
        unsigned state;
        if(e.type==MotionNotify) {point={e.xmotion.x,e.xmotion.y};state=e.xmotion.state;}
        else if(e.type==LeaveNotify) {point={-1,-1};state=e.xcrossing.state;}
        else {point={e.xbutton.x,e.xbutton.y};state=e.xbutton.state;}
        havePoint=true;
        modifiers=((state&ShiftMask)?MW_MOUSE_SHIFT:0)|((state&ControlMask)?MW_MOUSE_CTRL:0)|
                  ((state&Mod1Mask)?MW_MOUSE_ALT:0);
        if(e.type==MotionNotify || e.type==LeaveNotify) {motion(doc);return false;}
        Hit hit=hitTest(doc);
        Window *mw=lookup(doc,hit);
        unsigned which=e.xbutton.button;
        if(which==Button4 || which==Button5) {
            if(mw && e.type==ButtonPress)
                send(doc,hit,&Spot::m_sScrollwheelCallback,&Spot::m_dispid_ScrollwheelCallback,
                     (120L<<16)|(which==Button5?MW_MOUSE_SCROLL_BACK:0));
            return mw!=nullptr;
        }
        if(which<Button1 || which>Button3) return false;
        if(mw) position(*mw);
        if(e.type==ButtonPress) {
            cancelHover(doc);
            if(!(mw=lookup(doc,hit))) return false;
            long flags=which==Button1?MW_MOUSE_LH:which==Button2?MW_MOUSE_MIDDLE:MW_MOUSE_RH;
            if(lastButton==which && lastClick.window==hit.window && lastClick.spot==hit.spot &&
               e.xbutton.time-lastTime<=static_cast<Time>(multiClickTime) &&
               std::abs(point.x-lastClickPoint.x)<=4 && std::abs(point.y-lastClickPoint.y)<=4) {
                flags|=MW_MOUSE_DBL;lastButton=0;
            } else lastButton=which;
            lastTime=e.xbutton.time;lastClick=hit;lastClickPoint=point;
            pressed=hit;button=which;mw->m_sMouseDownHotspot=hit.spot;mw->m_FlagsOnMouseDown=flags;
            send(doc,hit,&Spot::m_sMouseDown,&Spot::m_dispid_MouseDown,flags);
            return true;
        }
        if(button!=which) return false;
        Hit old=pressed;pressed={};button=0;
        if(auto *origin=lookup(doc,old)) {
            long flags=origin->m_FlagsOnMouseDown;
            origin->m_client_mouseposition=point;
            bool active=origin->m_sMouseDownHotspot==old.spot;
            origin->m_sMouseDownHotspot.clear();
            if(active) {
                send(doc,old,&Spot::m_sReleaseCallback,&Spot::m_dispid_ReleaseCallback,flags);
                if(old.window==hit.window && old.spot==hit.spot)
                    send(doc,old,&Spot::m_sMouseUp,&Spot::m_dispid_MouseUp,flags);
                else send(doc,old,&Spot::m_sCancelMouseDown,&Spot::m_dispid_CancelMouseDown,flags);
            }
        }
        if(mw) motion(doc);
        return true;
    }
};
