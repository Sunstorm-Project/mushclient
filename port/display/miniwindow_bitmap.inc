// Platform-independent COLORREF backing store. Display conversion occurs at blit time.
static bool CMiniWindowSizeFits(long width,long height) {
    return width>=0 && height>=0 && (!height || size_t(width)<=std::vector<COLORREF>().max_size()/size_t(height));
}
void CMiniWindow::Create(long left,long top,long width,long height,short position,long flags,COLORREF background) {
    pixels.assign(size_t(width)*height,background&0xffffff);
    Position(left,top,position,flags);
    m_iWidth=width; m_iHeight=height; m_iBackgroundColour=background&0xffffff;
    m_bShow=false;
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
