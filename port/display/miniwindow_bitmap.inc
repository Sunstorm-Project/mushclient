// Platform-independent COLORREF backing store. Display conversion occurs at blit time.
static bool CMiniWindowSizeFits(long width,long height) {
    return width>=0 && height>=0 && (!height || size_t(width)<=std::vector<COLORREF>().max_size()/size_t(height));
}
void CMiniWindow::Create(long left,long top,long width,long height,short position,long flags,COLORREF background) {
    pixels.assign(size_t(width)*height,background&0xffffff);
    Position(left,top,position,flags);
    m_iWidth=width; m_iHeight=height; m_iBackgroundColour=background&0xffffff;
    m_bShow=false;
    if(!(flags&MINIWINDOW_KEEP_HOTSPOTS)) DeleteAllHotspots();
}
long CMiniWindow::Resize(long width,long height,long colour) {
    if (width==m_iWidth && height==m_iHeight) return eOK;
    std::vector<COLORREF> resized(size_t(width)*height,colour&0xffffff);
    long copied=std::min(width,m_iWidth);
    if(copied) for(long y=0;y<std::min(height,m_iHeight);++y)
        std::copy_n(pixels.begin()+size_t(y)*m_iWidth,copied,resized.begin()+size_t(y)*width);
    pixels.swap(resized); m_iWidth=width; m_iHeight=height;
    return eOK;
}
long CMiniWindow::GetPixel(long x,long y) const {
    if(x<0 || y<0 || x>=m_iWidth || y>=m_iHeight) return -1;
    return pixels[size_t(y)*m_iWidth+x];
}
long CMiniWindow::SetPixel(long x,long y,long colour) {
    if(x>=0 && y>=0 && x<m_iWidth && y<m_iHeight) pixels[size_t(y)*m_iWidth+x]=colour&0xffffff;
    return eOK;
}
long CMiniWindow::RectOp(short action,long l,long t,long r,long b,long colour1,long colour2) {
    r=FixRight(r); b=FixBottom(b);
    if(action==6 || action==7) {
        if(GetPixel(l,t)<0) return eOK;
        std::vector<bool> seen(pixels.size());
        std::vector<MiniPoint> todo{MiniPoint(l,t)};
        while(!todo.empty()){
            auto point=todo.back();todo.pop_back();
            long x=point.x,y=point.y, value=GetPixel(x,y);
            if(value<0 || ((value==colour1)!=(action==7))) continue;
            size_t i=size_t(y)*m_iWidth+x;
            if(seen[i]) continue;
            seen[i]=true;pixels[i]=colour2&0xffffff;
            todo.emplace_back(x-1,y);todo.emplace_back(x+1,y);
            todo.emplace_back(x,y-1);todo.emplace_back(x,y+1);
        }
        return eOK;
    }
    if(action<1 || action>4) return eUnknownOption;
    for(long y=std::max(0L,t);y<std::min(b,m_iHeight);++y)
        for(long x=std::max(0L,l);x<std::min(r,m_iWidth);++x) {
            auto &value=pixels[size_t(y)*m_iWidth+x];
            if(action==3) value^=0xffffff;
            else if(action==2 || x==l || y==t) value=colour1&0xffffff;
            else if(x==r-1 || y==b-1) value=(action==4?colour2:colour1)&0xffffff;
        }
    return eOK;
}
long CMiniWindow::Line(long x1,long y1,long x2,long y2,long colour,long style,long width) {
    long status=ValidatePenStyle(style,width);
    if(status!=eOK) return status;
    if((style&PS_STYLE_MASK)!=PS_NULL && drawing)
        drawing->line(*this,x1,y1,x2,y2,colour,style,width);
    return eOK;
}
long CMiniWindow::Font(LPCTSTR id,LPCTSTR name,double size,BOOL bold,BOOL italic,BOOL underline,
                       BOOL strike,short charset,short pitch) {
    fonts.erase(id);
    if(!*name && size==0) return eOK;
    auto font=drawing?drawing->font(name,size,bold,italic,underline,strike,charset,pitch):nullptr;
    if(!font) return eCannotAddFont;
    fonts[id]=std::move(font);
    return eOK;
}
long CMiniWindow::Text(LPCTSTR id,LPCTSTR text,long l,long t,long r,long b,long colour,BOOL unicode) {
    auto font=fonts.find(id);
    if(font==fonts.end()) return -2;
    return font->second->text(this,text,unicode,MiniRect(l,t,FixRight(r),FixBottom(b)),colour);
}
long CMiniWindow::TextWidth(LPCTSTR id,LPCTSTR text,BOOL unicode) {
    auto font=fonts.find(id);
    return font==fonts.end()?-2:font->second->text(nullptr,text,unicode,{},0);
}

long CMiniWindow::ImageFromWindow(LPCTSTR id,CMiniWindow *source) {
    try {
        Image image;
        image.bmWidth=source->GetWidth();
        image.bmHeight=source->GetHeight();
        if(image.bmWidth>LONG_MAX/4) return eBadParameter;
        image.bmWidthBytes=image.bmWidth*4;
        image.pixels=source->pixels;
        m_Images[id]=std::move(image);
    } catch(const std::bad_alloc &) {
        return eBadParameter;
    }
    return eOK;
}

// Average the source area covered by one destination pixel for a halftone stretch.
static COLORREF sampleMiniImage(const CMiniWindow::Image &image,double x0,double y0,double x1,double y1) {
    double red=0,green=0,blue=0;
    for(long y=long(y0);y<y1;++y) {
        double height=std::min(y1,double(y+1))-std::max(y0,double(y));
        for(long x=long(x0);x<x1;++x) {
            double weight=height*(std::min(x1,double(x+1))-std::max(x0,double(x)));
            COLORREF c=image.pixels[size_t(y)*image.bmWidth+x];
            red+=weight*GetRValue(c); green+=weight*GetGValue(c); blue+=weight*GetBValue(c);
        }
    }
    double area=(x1-x0)*(y1-y0);
    return RGB(int(red/area+0.5),int(green/area+0.5),int(blue/area+0.5));
}

long CMiniWindow::DrawImage(LPCTSTR id,long left,long top,long right,long bottom,short mode,
                            long srcLeft,long srcTop,long srcRight,long srcBottom) {
    auto it=m_Images.find(id);
    if(it==m_Images.end()) return eImageNotInstalled;
    const Image &image=it->second;
    double sourceWidth=(srcRight<=0?double(image.bmWidth)+srcRight:srcRight)-srcLeft;
    double sourceHeight=(srcBottom<=0?double(image.bmHeight)+srcBottom:srcBottom)-srcTop;
    if(sourceWidth<=0 || sourceHeight<=0) return eOK;
    if(mode<1 || mode>3) return eBadParameter;
    double endX=mode==2?FixRight(right):left+sourceWidth;
    double endY=mode==2?FixBottom(bottom):top+sourceHeight;
    if(endX==left || endY==top || image.pixels.empty()) return eOK;
    double scaleX=sourceWidth/(endX-left),scaleY=sourceHeight/(endY-top);
    long firstX=long(std::max(0.0,std::min(double(left),endX)));
    long firstY=long(std::max(0.0,std::min(double(top),endY)));
    for(long y=firstY;y<std::min(double(m_iHeight),std::max(double(top),endY));++y) {
        double sy=srcTop+(double(y)-top)*scaleY;
        double y0=std::max(0.0,std::min(sy,sy+scaleY));
        double y1=std::min(double(image.bmHeight),std::max(sy,sy+scaleY));
        if(y0>=y1) continue;
        for(long x=firstX;x<std::min(double(m_iWidth),std::max(double(left),endX));++x) {
            double sx=srcLeft+(double(x)-left)*scaleX;
            double x0=std::max(0.0,std::min(sx,sx+scaleX));
            double x1=std::min(double(image.bmWidth),std::max(sx,sx+scaleX));
            if(x0>=x1) continue;
            COLORREF c=mode==2?sampleMiniImage(image,x0,y0,x1,y1):image.pixels[size_t(y0)*image.bmWidth+long(x0)];
            if(mode!=3 || c!=image.pixels.front()) pixels[size_t(y)*m_iWidth+x]=c;
        }
    }
    return eOK;
}

long CMiniWindow::PaintImageAlpha(LPCTSTR id,MiniRect rect,MiniPoint source,double opacity,bool mask) {
    if(!(opacity>=0 && opacity<=1)) return eBadParameter;
    auto it=m_Images.find(id);
    if(it==m_Images.end() || it->second.bmBitsPixel!=32) return eImageNotInstalled;
    const Image &image=it->second;
    rect.left=std::max(0L,rect.left); rect.top=std::max(0L,rect.top);
    rect.right=std::min(m_iWidth,FixRight(rect.right));
    rect.bottom=std::min(m_iHeight,FixBottom(rect.bottom));
    source.x=std::max(0L,source.x); source.y=std::max(0L,source.y);
    for(long y=rect.top;y<rect.bottom;++y) {
        long long sy=static_cast<long long>(source.y)+y-rect.top;
        for(long x=rect.left;x<rect.right;++x) {
            long long sx=static_cast<long long>(source.x)+x-rect.left;
            unsigned alpha=0;
            COLORREF colour=0;
            if(sx<image.bmWidth && sy<image.bmHeight) {
                size_t index=size_t(sy)*image.bmWidth+size_t(sx);
                colour=image.pixels[index];
                if(!image.alpha.empty()) alpha=image.alpha[index];
            }
            COLORREF &base=pixels[size_t(y)*m_iWidth+x];
            auto blend=[&](int src,int dst) {
                int masked=(src*alpha+dst*(255-alpha))/255;
                return int(opacity*masked+(1-opacity)*dst+0.5);
            };
            base=mask?RGB(alpha,alpha,alpha):
                RGB(blend(GetRValue(colour),GetRValue(base)),blend(GetGValue(colour),GetGValue(base)),
                    blend(GetBValue(colour),GetBValue(base)));
        }
    }
    return eOK;
}
long CMiniWindow::DrawImageAlpha(LPCTSTR id,long l,long t,long r,long b,double opacity,long sx,long sy) {
    return PaintImageAlpha(id,{l,t,r,b},{sx,sy},opacity,false);
}
long CMiniWindow::GetImageAlpha(LPCTSTR id,long l,long t,long r,long b,long sx,long sy) {
    return PaintImageAlpha(id,{l,t,r,b},{sx,sy},1,true);
}
