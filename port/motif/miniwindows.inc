// X fonts and pen strokes supply a one-bit coverage mask. The document retains
// the actual RGB pixels so scripts can sample and edit them on an 8-bit TCX.
using mushworld::CMiniWindow;
using mushworld::MiniRect;
struct XMiniDrawing : mushworld::MiniDrawing {
    Display *display;
    Window output;
    Widget chrome;
    XMiniDrawing(Display *d,Window w,Widget theme):display(d),output(w),chrome(theme){}
    mushworld::MiniEdgePalette edgePalette() const override {
        Pixel face=0,highlight=0,shadow=0,ink=0;
        Colormap colormap=DefaultColormapOfScreen(XtScreen(chrome));
        XtVaGetValues(chrome,XmNbackground,&face,XmNtopShadowColor,&highlight,
            XmNbottomShadowColor,&shadow,XmNforeground,&ink,XmNcolormap,&colormap,NULL);
        XColor colours[4]{};
        colours[0].pixel=face;colours[1].pixel=highlight;
        colours[2].pixel=shadow;colours[3].pixel=ink;
        XQueryColors(display,colormap,colours,4);
        const auto rgb=[](const XColor &value){
            return RGB(value.red>>8,value.green>>8,value.blue>>8);
        };
        return {rgb(colours[0]),rgb(colours[1]),rgb(colours[2]),rgb(colours[3])};
    }
    template<typename Draw>
    void mask(CMiniWindow &window,MiniRect bounds,COLORREF colour,Draw draw) {
        paintMask(window,bounds,[colour](long,long)->long{return colour;},draw);
    }
    template<typename Colour,typename Draw>
    void paintMask(CMiniWindow &window,MiniRect bounds,Colour colour,Draw draw) {
        long x=std::max(0L,bounds.left),y=std::max(0L,bounds.top);
        long w=std::min(bounds.right,window.m_iWidth)-x;
        long h=std::min(bounds.bottom,window.m_iHeight)-y;
        if(w<=0 || h<=0) return;
        // Tile large operations within X11's drawable size limits.
        for(long ty=0;ty<h;ty+=1024) for(long tx=0;tx<w;tx+=1024) {
            unsigned width=std::min(1024L,w-tx),height=std::min(1024L,h-ty);
            Pixmap bits=XCreatePixmap(display,output,width,height,1);
            GC brush=XCreateGC(display,bits,0,nullptr);
            XSetForeground(display,brush,0);
            XFillRectangle(display,bits,brush,0,0,width,height);
            XSetForeground(display,brush,1);
            draw(bits,brush,x+tx,y+ty);
            XImage *image=XGetImage(display,bits,0,0,width,height,1,ZPixmap);
            if(image) {
                for(unsigned row=0;row<height;++row) for(unsigned col=0;col<width;++col)
                    if(XGetPixel(image,col,row)) {
                        long value=colour(x+tx+col,y+ty+row);
                        if(value>=0) window.SetPixel(x+tx+col,y+ty+row,value);
                    }
                XDestroyImage(image);
            }
            XFreeGC(display,brush);XFreePixmap(display,bits);
        }
    }
    struct Font : mushworld::MiniFont {
        XMiniDrawing &owner;
        XFontSet set;
        bool underline,strike;
        Font(XMiniDrawing &draw,XFontSet value,bool u,bool s):owner(draw),set(value),underline(u),strike(s){}
        ~Font(){XFreeFontSet(owner.display,set);}
        long text(CMiniWindow *window,const char *bytes,bool unicode,MiniRect box,COLORREF colour) override {
            if(!*bytes) return 0;
            int errorOffset=0;
            if(unicode && _pcre_valid_utf(reinterpret_cast<const unsigned char*>(bytes),strlen(bytes),&errorOffset)!=0)
                return -3;
            string local=unicode?encoding(bytes,"UTF-8",nl_langinfo(CODESET)):bytes;
            long width=XmbTextEscapement(set,local.data(),local.size());
            if(!window) return width;
            long clipped=std::min(width,box.right-box.left);
            auto logical=XExtentsOfFontSet(set)->max_logical_extent;
            MiniRect ink=box;
            ink.bottom=std::min(box.bottom,box.top+logical.height);
            owner.mask(*window,ink,colour,[&](Pixmap bits,GC gc,long x,long y){
                int baseline=box.top-y-logical.y,left=box.left-x;
                XmbDrawString(owner.display,bits,set,gc,left,baseline,local.data(),local.size());
                if(underline) XDrawLine(owner.display,bits,gc,left,baseline+1,left+width-1,baseline+1);
                if(strike) XDrawLine(owner.display,bits,gc,left,baseline+logical.y/3,left+width-1,baseline+logical.y/3);
            });
            return clipped;
        }
    };
    std::unique_ptr<mushworld::MiniFont> font(const char *name,double size,bool bold,bool italic,
                                              bool underline,bool strike,short charset,short pitch) override {
        auto *displayScreen=DefaultScreenOfDisplay(display);
        const unsigned dpi=unsigned(25.4*HeightOfScreen(displayScreen)/std::max(1,HeightMMOfScreen(displayScreen))+0.5);
        const double pointSize=std::clamp(size>0?size:10.0,1.0,1024.0);
        const auto points=FT_F26Dot6(pointSize*64);
        const FT_Pos target=long(points)*dpi/72;
        auto match=privateFonts.match(name,bold,italic,target);
        if(FT_Face face=match.second){
            FT_Error error=FT_Set_Char_Size(face,0,points,dpi,dpi);
            if(error && face->num_fixed_sizes>0){
                int nearest=0;
                for(int index=1;index<face->num_fixed_sizes;++index)
                    if(std::abs(long(face->available_sizes[index].y_ppem)-target)<
                       std::abs(long(face->available_sizes[nearest].y_ppem)-target))nearest=index;
                error=FT_Select_Size(face,nearest);
            }
            if(!error)return std::make_unique<PrivateMiniFont>(std::move(match.first),face,
                underline,strike,charset,pitch);
            FT_Done_Face(face);
        }
        string family=name;
        if(family.empty()) family=(pitch&3)==1?"courier":"helvetica";
        if(!strcasecmp(name,"Courier New")) family="courier";
        if(!strcasecmp(name,"Arial")) family="helvetica";
        if(!strcasecmp(name,"Times New Roman")) family="times";
        const string prefix="-*-"+family+"-"+(bold?"bold":"medium")+"-";
        const string suffix="-*-*-*-"+std::to_string(long(pointSize*10))+"-*-*-*-*-*-*";
        std::vector<string> candidates;
        if(name[0]=='-'){
            // An explicit XLFD already supplies the size, family and style.
            candidates.emplace_back(name);
        }else{
            candidates.push_back(prefix+(italic?"i":"r")+suffix);
            // Helvetica and Courier commonly advertise slanted faces as oblique.
            if(italic)candidates.push_back(prefix+"o"+suffix);
        }
        candidates.push_back("fixed");
        for(const auto &candidate:candidates) {
            char **missing=nullptr,*replacement=nullptr;int count=0;
            XFontSet set=XCreateFontSet(display,candidate.c_str(),&missing,&count,&replacement);
            if(missing) XFreeStringList(missing);
            if(!set) continue;
            auto result=std::make_unique<Font>(*this,set,underline,strike);
            XFontStruct **fonts=nullptr;
            char **names=nullptr;
            if(XFontsOfFontSet(set,&fonts,&names)<=0) continue;
            auto *primary=fonts[0];
            auto property=[&](const char *key,long fallback){
                unsigned long value=0;
                Atom atom=XInternAtom(display,key,True);
                return atom && XGetFontProperty(primary,atom,&value)?long(value):fallback;
            };
            auto atomName=[&](const char *key,const string &fallback){
                Atom atom=property(key,None);
                char *raw=atom?XGetAtomName(display,atom):nullptr;
                string value=raw?raw:fallback;
                if(raw) XFree(raw);
                return value;
            };
            auto &m=result->metrics;
            const auto logical=XExtentsOfFontSet(set)->max_logical_extent;
            m.tmHeight=logical.height;m.tmAscent=-logical.y;m.tmDescent=m.tmHeight-m.tmAscent;
            m.tmInternalLeading=std::max(0L,m.tmHeight-property("PIXEL_SIZE",m.tmHeight));
            m.tmAveCharWidth=(property("AVERAGE_WIDTH",10*XTextWidth(primary,"x",1))+5)/10;
            m.tmMaxCharWidth=primary->max_bounds.width;
            string weight=atomName("WEIGHT_NAME","medium"),slant=atomName("SLANT","r");
            m.tmWeight=!strcasecmp(weight.c_str(),"bold")?700:400;
            m.tmItalic=strcasecmp(slant.c_str(),"r")!=0;
            m.tmUnderlined=underline;m.tmStruckOut=strike;
            m.tmFirstChar=(primary->min_byte1<<8)|primary->min_char_or_byte2;
            m.tmLastChar=(primary->max_byte1<<8)|primary->max_char_or_byte2;
            m.tmDefaultChar=primary->default_char;
            m.tmPitchAndFamily=(pitch&0xf0)|(primary->min_bounds.width!=primary->max_bounds.width);
            m.tmCharSet=charset;
            auto *screen=DefaultScreenOfDisplay(display);
            m.tmDigitizedAspectX=property("RESOLUTION_X",long(25.4*WidthOfScreen(screen)/std::max(1,WidthMMOfScreen(screen))+0.5));
            m.tmDigitizedAspectY=property("RESOLUTION_Y",long(25.4*HeightOfScreen(screen)/std::max(1,HeightMMOfScreen(screen))+0.5));
            result->face=atomName("FAMILY_NAME",candidate=="fixed"?candidate:family).c_str();
            return result;
        }
        return nullptr;
    }
    void setPen(GC gc,long style,long pen) {
            int base=style&15;
            bool dashed=base>=1 && base<=4;
            int cap=(style&0xf00)==256?CapProjecting:((style&0xf00)==512?CapButt:CapRound);
            XSetLineAttributes(display,gc,pen==1?0:pen,dashed?LineOnOffDash:LineSolid,pen==1?CapNotLast:cap,(style&0xf000)==4096?JoinBevel:(style&0xf000)==8192?JoinMiter:JoinRound);
            if(dashed){
                static const char patterns[][6]={{6,2},{1,2},{6,2,1,2},{6,2,1,2,1,2}};
                static const int lengths[]={2,2,4,6};
                XSetDashes(display,gc,0,patterns[base-1],lengths[base-1]);
            }
    }
    static bool clipStroke(mushworld::MiniPoint first,mushworld::MiniPoint last,
                           long tx,long ty,XPoint &a,XPoint &b,double &lo,double &hi) {
        const double x=double(first.x)-tx,y=double(first.y)-ty;
        const double dx=double(last.x)-first.x,dy=double(last.y)-first.y;
        auto clipAxis=[&](double origin,double delta) {
            if(delta==0) return origin>=SHRT_MIN && origin<=SHRT_MAX;
            double low=(SHRT_MIN-origin)/delta,high=(SHRT_MAX-origin)/delta;
            lo=std::max(lo,std::min(low,high));hi=std::min(hi,std::max(low,high));
            return lo<=hi;
        };
        if(!clipAxis(x,dx) || !clipAxis(y,dy)) return false;
        auto point=[&](double t){return XPoint{short(std::lround(x+t*dx)),short(std::lround(y+t*dy))};};
        a=point(lo);b=point(hi);
        return true;
    }
    void line(CMiniWindow &window,long x1,long y1,long x2,long y2,COLORREF colour,long style,long width) override {
        const long pen=std::clamp(width,1L,65535L),margin=pen/2+1;
        const MiniRect box(std::max(0L,std::min(x1,x2))-margin,std::max(0L,std::min(y1,y2))-margin,
            long(std::min<double>(window.m_iWidth,double(std::max(x1,x2))+margin+1)),
            long(std::min<double>(window.m_iHeight,double(std::max(y1,y2))+margin+1)));
        mask(window,box,colour,[&](Pixmap bits,GC gc,long x,long y){
            // MUSHclient accepts long coordinates. X11 stroke points are signed 16-bit.
            XPoint first{},last{};
            double lo=0,hi=1;
            if(!clipStroke({x1,y1},{x2,y2},x,y,first,last,lo,hi)) return;
            setPen(gc,style,pen);
            XDrawLine(display,bits,gc,first.x,first.y,last.x,last.y);
        });
    }
    int menu(long x,long y,int align,const std::vector<mushworld::MiniMenuItem> &items) override {
        using Item=mushworld::MiniMenuItem;
        Widget owner=XtWindowToWidget(display,output);
        if(!owner) return 0;
        Widget popup=XmCreatePopupMenu(owner,const_cast<char*>("miniMenu"),nullptr,0);
        struct Selection {bool done=false;int command=0;} selected;
        struct Choice {Selection *state;int command;};
        std::vector<Choice> choices;
        choices.reserve(items.size());
        std::vector<Widget> panes(items.size());
        for(size_t i=0;i<items.size();++i) {
            const auto &item=items[i];
            Widget parent=item.parent<0?popup:panes[item.parent];
            if(item.kind==Item::Separator) {
                XtVaCreateManagedWidget("separator",xmSeparatorGadgetClass,parent,NULL);
                continue;
            }
            KeySym mnemonic=0;
            XmString title=label(caption(item.text,&mnemonic));
            Widget w;
            if(item.kind==Item::Submenu) {
                panes[i]=XmCreatePulldownMenu(parent,const_cast<char*>("submenu"),nullptr,0);
                w=XtVaCreateManagedWidget("cascade",xmCascadeButtonWidgetClass,parent,
                    XmNsubMenuId,panes[i],XmNmappingDelay,0,XmNlabelString,title,XmNmnemonic,mnemonic,NULL);
            } else {
                w=XtVaCreateManagedWidget("choice",item.checked?xmToggleButtonWidgetClass:xmPushButtonWidgetClass,
                    parent,XmNlabelString,title,XmNmnemonic,mnemonic,NULL);
                if(item.checked) XmToggleButtonSetState(w,True,False);
                XtSetSensitive(w,!item.disabled);
                choices.push_back({&selected,item.command});
                XtAddCallback(w,item.checked?XmNvalueChangedCallback:XmNactivateCallback,
                    [](Widget,XtPointer data,XtPointer){
                        auto &choice=*static_cast<Choice*>(data);
                        choice.state->command=choice.command;choice.state->done=true;
                    },&choices.back());
            }
            XmStringFree(title);inheritFont(w);
        }
        XtAddCallback(popup,XmNunmapCallback,[](Widget,XtPointer data,XtPointer){
            static_cast<Selection*>(data)->done=true;
        },&selected);
        Position ox=0,oy=0;
        XtTranslateCoords(owner,0,0,&ox,&oy);
        Dimension width=0,height=0;
        XtVaGetValues(popup,XmNwidth,&width,XmNheight,&height,NULL);
        XButtonPressedEvent event{};
        event.type=ButtonPress;event.display=display;event.window=output;
        event.root=RootWindowOfScreen(XtScreen(owner));event.button=Button3;event.same_screen=True;
        event.time=XtLastTimestampProcessed(display);
        event.x_root=ox+x-((align&2)?width:(align&1)?width/2:0);
        event.y_root=oy+y-((align&8)?height:(align&4)?height/2:0);
        XmMenuPosition(popup,&event);
        XtManageChild(popup);
        XtAppContext context=XtWidgetToApplicationContext(owner);
        while(!selected.done && XtIsManaged(popup)) XtAppProcessEvent(context,XtIMXEvent);
        XtDestroyWidget(XtParent(popup));
        return selected.command;
    }
    void strokePath(CMiniWindow &window,const std::vector<mushworld::MiniPoint> &points,long colour,long style,long width) override {
        long pen=std::clamp(width,1L,65535L),margin=pen/2+1;
        auto first=points.front();
        MiniRect box(first.x,first.y,first.x,first.y);
        for(auto p:points) {
            box.left=std::min(box.left,p.x);box.right=std::max(box.right,p.x);
            box.top=std::min(box.top,p.y);box.bottom=std::max(box.bottom,p.y);
        }
        box.left=std::max(0L,box.left)-margin;box.top=std::max(0L,box.top)-margin;
        box.right=long(std::min<double>(window.m_iWidth,double(box.right)+margin+1));
        box.bottom=long(std::min<double>(window.m_iHeight,double(box.bottom)+margin+1));
        mask(window,box,colour,[&](Pixmap bits,GC gc,long tx,long ty){
            setPen(gc,style,pen);
            std::vector<XPoint> run;
            auto flush=[&](){
                if(run.size()>1) XDrawLines(display,bits,gc,run.data(),run.size(),CoordModeOrigin);
                run.clear();
            };
            for(size_t i=1;i<points.size();++i) {
                // Keep adjacent segments together so joins and dash phase survive corners.
                XPoint a{},b{};
                double lo=0,hi=1;
                if(!clipStroke(points[i-1],points[i],tx,ty,a,b,lo,hi)){flush();continue;}
                if(!run.empty() && (lo>0 || run.back().x!=a.x || run.back().y!=a.y)) flush();
                if(run.empty()) run.push_back(a);
                run.push_back(b);
                if(hi<1 || run.size()>=size_t(XMaxRequestSize(display)-4)) flush();
            }
            flush();
        });
    }
    void shape(CMiniWindow &window,short action,MiniRect box,mushworld::MiniPoint first,mushworld::MiniPoint last,
               long penColour,long style,long penWidth,const mushworld::MiniBrush &brush) override {
        long long w=static_cast<long long>(box.right)-box.left,h=static_cast<long long>(box.bottom)-box.top;
        if(w<=0 || h<=0 || (action!=2 && (w>65535 || h>65535))) return;
        long pen=std::clamp(penWidth,1L,65535L);
        const bool insideFrame=(style&15)==6 && pen>1;
        const int framePen=insideFrame?std::min<long long>({pen,w,h}):pen;
        auto render=[&](Pixmap bits,GC gc,long tx,long ty,bool fill) {
            // X centres the stroke on the path. Inset the outline for the
            // GDI inside-frame pen while keeping the brush in the original box.
            const bool insetOutline=insideFrame && !fill;
            const int inset=insetOutline?framePen/2:0;
            const int trim=fill?0:(insetOutline?framePen:1);
            if(action==2) {
                const long long left=static_cast<long long>(box.left)-tx+inset;
                const long long top=static_cast<long long>(box.top)-ty+inset;
                const long long right=left+w-trim,bottom=top+h-trim;
                if(fill) {
                    // Each mask tile is at most 1024 pixels in either dimension.
                    const long long x=std::max(0LL,left),y=std::max(0LL,top);
                    const long long r=std::min(1024LL,right),b=std::min(1024LL,bottom);
                    if(x<r && y<b) XFillRectangle(display,bits,gc,x,y,r-x,b-y);
                }else{
                    setPen(gc,style,framePen);
                    if(left>=SHRT_MIN && left<=SHRT_MAX && top>=SHRT_MIN && top<=SHRT_MAX &&
                       right-left<=USHRT_MAX && bottom-top<=USHRT_MAX) {
                        XDrawRectangle(display,bits,gc,left,top,right-left,bottom-top);
                    }else{
                        // Clip each real edge. Clipping the box would invent a
                        // border along the edge of the visible mask.
                        const long l=box.left+inset,t=box.top+inset;
                        const long r=box.right-(trim-inset),b=box.bottom-(trim-inset);
                        const mushworld::MiniPoint corners[]={{l,t},{r,t},{r,b},{l,b},{l,t}};
                        for(size_t i=0;i<4;++i){
                            XPoint from{},to{};
                            double lo=0,hi=1;
                            if(clipStroke(corners[i],corners[i+1],tx,ty,from,to,lo,hi))
                                XDrawLine(display,bits,gc,from.x,from.y,to.x,to.y);
                        }
                    }
                }
                return;
            }
            long x=box.left-tx+inset,y=box.top-ty+inset;
            int width=int(w)-trim,height=int(h)-trim;
            if(!fill) setPen(gc,style,framePen);
            auto arc=[&](int ax,int ay,int aw,int ah,int start,int sweep) {
                if(fill) XFillArc(display,bits,gc,ax,ay,aw,ah,start,sweep);
                else XDrawArc(display,bits,gc,ax,ay,aw,ah,start,sweep);
            };
            const int cornerTrim=insetOutline?framePen-1:0;
            if(action==3 && (first.x<=cornerTrim || first.y<=cornerTrim)) {
                if(fill) XFillRectangle(display,bits,gc,x,y,width,height);
                else XDrawRectangle(display,bits,gc,x,y,width,height);
            } else if(action==3) {
                int ew=std::min<long>(width,first.x-cornerTrim),eh=std::min<long>(height,first.y-cornerTrim);
                if(fill){
                    XFillRectangle(display,bits,gc,x+ew/2,y,width-ew+1,height);
                    XFillRectangle(display,bits,gc,x,y+eh/2,width,height-eh+1);
                } else {
                    XDrawLine(display,bits,gc,x+ew/2,y,x+width-ew/2,y);
                    XDrawLine(display,bits,gc,x+ew/2,y+height,x+width-ew/2,y+height);
                    XDrawLine(display,bits,gc,x,y+eh/2,x,y+height-eh/2);
                    XDrawLine(display,bits,gc,x+width,y+eh/2,x+width,y+height-eh/2);
                }
                arc(x,y,ew,eh,90*64,90*64);arc(x+width-ew,y,ew,eh,0,90*64);
                arc(x,y+height-eh,ew,eh,180*64,90*64);arc(x+width-ew,y+height-eh,ew,eh,270*64,90*64);
            } else if(action==1) arc(x,y,width,height,0,360*64);
            else {
                double cx=box.left+w/2.,cy=box.top+h/2.;
                auto angle=[&](mushworld::MiniPoint p){return std::atan2((cy-p.y)/h,(p.x-cx)/w);};
                const double rad=64*180/std::acos(-1.);
                double a=angle(first),b=angle(last);
                int start=std::lround(a*rad),sweep=std::lround(b*rad)-start;
                if(sweep<=0)sweep+=360*64;
                XSetArcMode(display,gc,action==4?ArcChord:ArcPieSlice);
                arc(x,y,width,height,start,sweep);
                if(!fill && action!=6 && sweep!=360*64){
                    auto px=[&](double k){return int(x+std::lround(width*(1+std::cos(k))/2));};
                    auto py=[&](double k){return int(y+std::lround(height*(1-std::sin(k))/2));};
                    if(action==4) XDrawLine(display,bits,gc,px(a),py(a),px(b),py(b));
                    else {
                        XDrawLine(display,bits,gc,px(a),py(a),x+width/2,y+height/2);
                        XDrawLine(display,bits,gc,x+width/2,y+height/2,px(b),py(b));
                    }
                }
            }
        };
        if(brush) paintMask(window,box,brush,[&](Pixmap p,GC gc,long x,long y){render(p,gc,x,y,true);});
        if((style&15)!=5) {
            long margin=pen/2+1;
            MiniRect bounds(std::max(0L,box.left)-margin,std::max(0L,box.top)-margin,
                long(std::min<long long>(LONG_MAX,static_cast<long long>(box.right)+margin)),
                long(std::min<long long>(LONG_MAX,static_cast<long long>(box.bottom)+margin)));
            mask(window,insideFrame?box:bounds,penColour,
                [&](Pixmap p,GC gc,long x,long y){render(p,gc,x,y,false);});
        }
    }

};

// Keep the converted pixels on the X server. Most output repaints only scroll
// the text; a miniwindow may also be edited in place by a Lua draw callback.
struct MiniwindowPixmap {
    Display *display=nullptr;
    Pixmap image=None,mask=None;
    std::vector<COLORREF> pixels;
    long sourceWidth=0,sourceHeight=0;
    long width=0,height=0,offsetX=0,offsetY=0;
    bool transparent=false;
    COLORREF background=0;

    ~MiniwindowPixmap(){clear();}
    void clear(){
        if(image)XFreePixmap(display,image);
        if(mask)XFreePixmap(display,mask);
        image=None;
        mask=None;
    }
};
using MiniwindowPixmaps=std::map<std::string,MiniwindowPixmap>;

static void paintMiniwindows(mushworld::WorldOptions *doc,Widget draw,Widget frame,Drawable target,GC gc,
                             OutputColours &colours,MiniwindowPixmaps &pixmaps,bool underneath) {
    if(!doc || doc->m_MiniWindows.empty()){
        pixmaps.clear();
        return;
    }
    for(auto it=pixmaps.begin();it!=pixmaps.end();){
        if(!doc->m_MiniWindows.count(it->first))it=pixmaps.erase(it);
        else ++it;
    }
    Dimension width,height,frameWidth,frameHeight;
    XtVaGetValues(draw,XmNwidth,&width,XmNheight,&height,NULL);
    XtVaGetValues(frame,XmNwidth,&frameWidth,XmNheight,&frameHeight,NULL);
    doc->LayoutMiniWindows({0,0,width,height},{0,0,frameWidth,frameHeight},underneath);
    Display *d=XtDisplay(draw);
    for(auto &entry:doc->m_MiniWindowsOrder) {
        auto &mw=*entry.second;
        if(!mw.m_bShow || mw.m_bTemporarilyHide || !mw.m_iWidth || !mw.m_iHeight ||
           bool(mw.m_iFlags & MINIWINDOW_DRAW_UNDERNEATH)!=underneath) continue;
        bool tile=mw.m_iPosition==13;
        long left=tile?0:mw.m_rect.left,top=tile?0:mw.m_rect.top;
        if(tile) mw.m_rect={0,0,width,height};
        else mw.m_rect={left,top,long(std::clamp<long long>((long long)left+mw.m_iWidth,LONG_MIN,LONG_MAX)),
                                 long(std::clamp<long long>((long long)top+mw.m_iHeight,LONG_MIN,LONG_MAX))};
        long x=std::max(0L,left),y=std::max(0L,top);
        long w=tile?width:std::min<long long>(width,(long long)left+mw.m_iWidth)-x;
        long h=tile?height:std::min<long long>(height,(long long)top+mw.m_iHeight)-y;
        if(w<=0 || h<=0) continue;
        const bool transparent=!tile && (mw.m_iFlags & MINIWINDOW_TRANSPARENT);
        const long offsetX=(static_cast<long long>(x)-left)%mw.m_iWidth;
        const long offsetY=(static_cast<long long>(y)-top)%mw.m_iHeight;
        auto &cache=pixmaps[entry.first];
        if(!cache.image || cache.width!=w || cache.height!=h ||
           cache.sourceWidth!=mw.m_iWidth || cache.sourceHeight!=mw.m_iHeight ||
           cache.offsetX!=offsetX || cache.offsetY!=offsetY ||
           cache.transparent!=transparent || (transparent && cache.background!=mw.m_iBackgroundColour) ||
           cache.pixels!=mw.pixels){
            XWindowAttributes attr{};
            if(!XGetWindowAttributes(d,XtWindow(draw),&attr))continue;
            XImage *image=XCreateImage(d,attr.visual,attr.depth,ZPixmap,0,nullptr,w,h,32,0);
            if(!image) continue;
            image->data=static_cast<char*>(calloc(h,image->bytes_per_line));
            if(!image->data){XDestroyImage(image);continue;}
            size_t stride=(w+7)/8;
            std::vector<char> mask(transparent?stride*h:0);
            for(long row=0;row<h;++row) {
                size_t sy=(offsetY+row)%mw.m_iHeight;
                const COLORREF *source=mw.pixels.data()+sy*mw.m_iWidth;
                for(long col=0;col<w;) {
                    size_t sx=(offsetX+col)%mw.m_iWidth;
                    COLORREF colour=source[sx];
                    long count=1,available=std::min<long>(w-col,mw.m_iWidth-sx);
                    while(count<available && source[sx+count]==colour) ++count;
                    auto pixel=colours.pixel(colour);
                    if(image->bits_per_pixel==8)
                        memset(image->data+row*image->bytes_per_line+col,pixel,count);
                    else
                        for(long i=0;i<count;++i) XPutPixel(image,col+i,row,pixel);
                    if(transparent && colour!=mw.m_iBackgroundColour)
                        for(long i=col;i<col+count;++i) mask[row*stride+i/8]|=1<<(i%8);
                    col+=count;
                }
            }
            cache.clear();
            cache.display=d;
            cache.image=XCreatePixmap(d,target,w,h,attr.depth);
            XPutImage(d,cache.image,gc,image,0,0,0,0,w,h);
            XDestroyImage(image);
            if(transparent)cache.mask=XCreateBitmapFromData(d,target,mask.data(),w,h);
            cache.pixels=mw.pixels;
            cache.sourceWidth=mw.m_iWidth;
            cache.sourceHeight=mw.m_iHeight;
            cache.width=w;
            cache.height=h;
            cache.offsetX=offsetX;
            cache.offsetY=offsetY;
            cache.transparent=transparent;
            cache.background=mw.m_iBackgroundColour;
        }
        if(cache.mask){
            XSetClipOrigin(d,gc,x,y);
            XSetClipMask(d,gc,cache.mask);
        }
        XSetGraphicsExposures(d,gc,False);
        XCopyArea(d,cache.image,target,gc,0,0,w,h,x,y);
        if(cache.mask){
            XSetClipMask(d,gc,None);
            XSetClipOrigin(d,gc,0,0);
        }
    }
}
