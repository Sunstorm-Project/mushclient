InfoBarModel &infoModel(){return windows?windows->infoBar:localInfoBar;}

void bindInfoBar(mushworld::WorldOptions &doc){
    doc.onInfoVisible=[this](bool visible){infoModel().visible=visible;notifyInfoBars();};
    doc.onInfoText=[this](const CString &text){
        if(text.IsEmpty())return;
        auto &model=infoModel();
        if(!model.runs.empty() && model.runs.back().style==model.current)model.runs.back().text+=text.str();
        else model.runs.push_back({model.current,text.str()});
        notifyInfoBars();
    };
    doc.onInfoClear=[this]{
        auto &model=infoModel();
        model.runs.clear();
        model.current={};
        notifyInfoBars();
    };
    doc.onInfoColour=[this](COLORREF colour,bool background){
        if(background){infoModel().background=colour;notifyInfoBars();}
        else infoModel().current.colour=colour;
    };
    doc.onInfoFont=[this](const CString &name,short size,short style){
        auto &current=infoModel().current;
        if(!name.IsEmpty())current.font=name.str();
        if(size>0)current.size=size;
        current.flags=style&15;
    };
}

void notifyInfoBars(){
    if(windows){
        for(auto &client:windows->clients)if(client->running)client->updateInfoBar();
    }else updateInfoBar();
}

void layoutInfoBar(){
    const bool statusVisible=XtIsManaged(status);
    const bool infoVisible=XtIsManaged(infoWidget);
    XtVaSetValues(infoWidget,XmNbottomAttachment,statusVisible?XmATTACH_WIDGET:XmATTACH_FORM,
        XmNbottomWidget,status,NULL);
    XtVaSetValues(paned,XmNbottomAttachment,infoVisible||statusVisible?XmATTACH_WIDGET:XmATTACH_FORM,
        XmNbottomWidget,infoVisible?infoWidget:status,NULL);
}

void updateInfoBar(){
    if(!infoWidget || !paned)return;
    const bool visible=infoModel().visible;
    if(visible!=bool(XtIsManaged(infoWidget))){
        if(visible)XtManageChild(infoWidget);
        else XtUnmanageChild(infoWidget);
        layoutInfoBar();
    }
    if(visible)paintInfoBar();
    for(Widget item:menuItems[mushmenu::ID_VIEW_INFOBAR])XmToggleButtonSetState(item,visible,False);
}

XFontSet infoFont(const InfoBarModel::Style &style){
    if(style.font.empty() && style.size<=0){
        XFontSet chosen=(style.flags&1)?((style.flags&2)?boldItalic:bold):((style.flags&2)?italic:normal);
        return chosen?chosen:normal;
    }
    auto key=std::make_tuple(style.font,style.size,short(style.flags&3));
    auto result=infoFonts.emplace(std::move(key),nullptr);
    if(result.second)result.first->second=loadStyledFont(style.font,style.size,style.flags);
    return result.first->second?result.first->second:normal;
}

void paintInfoBar(){
    if(!XtIsRealized(infoWidget) || !outputColours || !normal)return;
    const auto &model=infoModel();
    struct Segment {string text;XFontSet font;Pixel colour;short flags;int width=0;};
    struct Row {
        std::vector<Segment> segments;
        int above=0,below=0,width=0;
        void include(XFontSet font){
            const auto &extents=XExtentsOfFontSet(font)->max_logical_extent;
            above=std::max(above,int(-extents.y));
            below=std::max(below,int(extents.height+extents.y));
        }
        int height() const{return above+std::max(2,below);}
    };
    std::vector<Row> rows(1);
    rows.back().include(normal);
    Pixel foreground=0,background=0;
    Dimension height,width;
    XtVaGetValues(infoWidget,XmNforeground,&foreground,XmNbackground,&background,
        XmNheight,&height,XmNwidth,&width,NULL);
    const int available=std::max(1,int(width)-8);
    infoPaintWidth=width;
    if(model.background)background=outputColours->pixel(*model.background);
    auto lineBreak=[&]{
        rows.emplace_back();
        rows.back().include(normal);
    };
    auto append=[&](Segment segment){
        auto &row=rows.back();
        row.include(segment.font);
        row.width+=segment.width;
        if(!row.segments.empty()){
            auto &last=row.segments.back();
            if(last.font==segment.font && last.colour==segment.colour && last.flags==segment.flags){
                last.text+=segment.text;
                last.width+=segment.width;
                return;
            }
        }
        row.segments.push_back(std::move(segment));
    };
    std::vector<Segment> word;
    int wordWidth=0;
    auto flushWord=[&]{
        if(word.empty())return;
        if(rows.back().width && rows.back().width+wordWidth>available)lineBreak();
        for(auto &segment:word){
            if(rows.back().width+segment.width<=available){
                append(std::move(segment));
                continue;
            }
            // A single word may exceed the window. Split only at complete locale characters.
            std::mbstate_t state{};
            for(size_t offset=0;offset<segment.text.size();){
                const char *begin=segment.text.data()+offset;
                size_t bytes=std::mbrlen(begin,segment.text.size()-offset,&state);
                if(bytes==size_t(-1) || bytes==size_t(-2) || !bytes){state={};bytes=1;}
                const int extent=XmbTextEscapement(segment.font,begin,bytes);
                if(rows.back().width && rows.back().width+extent>available)lineBreak();
                append({string(begin,bytes),segment.font,segment.colour,segment.flags,extent});
                offset+=bytes;
            }
        }
        word.clear();
        wordWidth=0;
    };
    for(const auto &run:model.runs){
        auto font=infoFont(run.style);
        const Pixel colour=run.style.colour?outputColours->pixel(*run.style.colour):foreground;
        for(size_t start=0;start<run.text.size();){
            const auto end=run.text.find_first_of(" \t\r\n",start);
            if(end!=start){
                const size_t length=end==string::npos?end:end-start;
                auto text=encoding(run.text.substr(start,length),"UTF-8",nl_langinfo(CODESET));
                const int extent=XmbTextEscapement(font,text.data(),text.size());
                wordWidth+=extent;
                word.push_back({std::move(text),font,colour,run.style.flags,extent});
            }
            if(end==string::npos)break;
            const char delimiter=run.text[end];
            start=end+1;
            if(delimiter=='\r')continue;
            flushWord();
            if(delimiter=='\n')lineBreak();
            else{
                string spaces(delimiter=='\t'?4:1,' ');
                const int extent=XmbTextEscapement(font,spaces.data(),spaces.size());
                if(rows.back().width+extent<=available)
                    append({std::move(spaces),font,colour,run.style.flags,extent});
            }
        }
    }
    flushWord();
    size_t first=rows.size()-1;
    int used=rows[first].height()+6;
    while(first>0 && used+rows[first-1].height()<=100)used+=rows[--first].height();
    const int target=std::clamp(used,24,100);
    if(int(height)!=target)XtVaSetValues(infoWidget,XmNheight,Dimension(target),NULL);
    Window window=XtWindow(infoWidget);
    if(!infoGC)infoGC=XCreateGC(display,window,0,nullptr);
    XSetWindowBackground(display,window,background);
    XClearWindow(display,window);
    int top=3;
    for(size_t row=first;row<rows.size();++row){
        int x=4;
        const int y=top+rows[row].above;
        for(const auto &run:rows[row].segments){
            XSetForeground(display,infoGC,run.colour);
            XmbDrawString(display,window,run.font,infoGC,x,y,run.text.data(),run.text.size());
            const int width=run.width;
            if(run.flags&4)XDrawLine(display,window,infoGC,x,y+1,x+width,y+1);
            if(run.flags&8)XDrawLine(display,window,infoGC,x,y-rows[row].above/3,x+width,y-rows[row].above/3);
            x+=width;
        }
        top+=rows[row].height();
    }
}
