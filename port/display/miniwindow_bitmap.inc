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

// The original filters operate on Windows DIB scanlines. Keep the padding and
// row direction, and convert COLORREFs explicitly on big-endian SPARC.
static long BytesPerLine(long width,int depth) {
    return long(((static_cast<long long>(width)*depth+31)/32)*4);
}
#include "miniwindow_effects.inc"

struct MiniDib {
    long width,height,stride;
    std::vector<unsigned char> bytes;
    MiniDib(const std::vector<COLORREF> &pixels,long pitch,long x,long y,long w,long h):
        width(w),height(h),stride(BytesPerLine(w,24)) {
        if(stride<=0 || height>LONG_MAX/stride) throw std::bad_alloc();
        bytes.resize(size_t(stride)*height);
        for(long row=0;row<h;++row) {
            const COLORREF *src=pixels.data()+size_t(y+row)*pitch+x;
            unsigned char *dst=bytes.data()+size_t(h-row-1)*stride;
            for(long col=0;col<w;++col,dst+=3) {
                dst[0]=GetBValue(src[col]);dst[1]=GetGValue(src[col]);dst[2]=GetRValue(src[col]);
            }
        }
    }
    void write(CMiniWindow &window,long x,long y) const {
        for(long row=0;row<height;++row) {
            const unsigned char *src=bytes.data()+size_t(height-row-1)*stride;
            COLORREF *dst=window.pixels.data()+size_t(y+row)*window.GetWidth()+x;
            for(long col=0;col<width;++col,src+=3) dst[col]=RGB(src[2],src[1],src[0]);
        }
    }
};
static MiniRect clipEffectRect(MiniRect rect,long width,long height) {
    rect.left=std::clamp(rect.left,0L,width);
    rect.top=std::clamp(rect.top,0L,height);
    rect.right=std::clamp(rect.right<=0?width+rect.right:rect.right,0L,width);
    rect.bottom=std::clamp(rect.bottom<=0?height+rect.bottom:rect.bottom,0L,height);
    return rect;
}
static long compositeImage(CMiniWindow &window,const CMiniWindow::Image &image,const CMiniWindow::Image *mask,
                           MiniRect dest,MiniRect source,short mode,double opacity) try {
    dest=clipEffectRect(dest,window.GetWidth(),window.GetHeight());
    source=clipEffectRect(source,image.bmWidth,image.bmHeight);
    long w=std::min(dest.right-dest.left,source.right-source.left);
    long h=std::min(dest.bottom-dest.top,source.bottom-source.top);
    if(w<=0 || h<=0) return eOK;
    if(mask && (mask->bmWidth<source.left+w || mask->bmHeight<source.top+h)) return eBadParameter;
    MiniDib top(image.pixels,image.bmWidth,source.left,source.top,w,h);
    MiniDib base(window.pixels,window.GetWidth(),dest.left,dest.top,w,h);
    long result;
    if(mask) {
        MiniDib weights(mask->pixels,mask->bmWidth,source.left,source.top,w,h);
        COLORREF key=image.pixels[size_t(source.top)*image.bmWidth+source.left];
        result=mergeRows(top.bytes.data(),base.bytes.data(),weights.bytes.data(),h,base.stride,key,mode,opacity);
    } else result=blendRows(top.bytes.data(),base.bytes.data(),h,base.stride,mode,opacity);
    if(result==eOK) base.write(window,dest.left,dest.top);
    return result;
} catch(const std::bad_alloc &) {return eBadParameter;}
long CMiniWindow::BlendImage(LPCTSTR id,long l,long t,long r,long b,short mode,double opacity,
                             long sl,long st,long sr,long sb) {
    auto it=m_Images.find(id);
    if(it==m_Images.end()) return eImageNotInstalled;
    if(!(opacity>=0 && opacity<=1)) return eBadParameter;
    return compositeImage(*this,it->second,nullptr,{l,t,r,b},{sl,st,sr,sb},mode,opacity);
}
long CMiniWindow::MergeImageAlpha(LPCTSTR id,LPCTSTR maskId,long l,long t,long r,long b,short mode,
                                  double opacity,long sl,long st,long sr,long sb) {
    if(!(opacity>=0 && opacity<=1)) return eBadParameter;
    auto image=m_Images.find(id),mask=m_Images.find(maskId);
    if(image==m_Images.end() || mask==m_Images.end()) return eImageNotInstalled;
    return compositeImage(*this,image->second,&mask->second,{l,t,r,b},{sl,st,sr,sb},mode,opacity);
}
long CMiniWindow::Filter(long l,long t,long r,long b,short op,double options) try {
    MiniRect rect=clipEffectRect({l,t,r,b},m_iWidth,m_iHeight);
    long w=rect.right-rect.left,h=rect.bottom-rect.top;
    if(w<=0 || h<=0) return eOK;
    MiniDib base(pixels,m_iWidth,rect.left,rect.top,w,h);
    long result=filterRows(base.bytes.data(),w,h,op,options);
    if(result==eOK) base.write(*this,rect.left,rect.top);
    return result;
} catch(const std::bad_alloc &) {return eBadParameter;}
long CMiniWindow::Gradient(long l,long t,long r,long b,long start,long end,short mode) {
    r=FixRight(r);b=FixBottom(b);
    long long w=static_cast<long long>(r)-l,h=static_cast<long long>(b)-t;
    if(w<=0 || h<=0) return eOK;
    if(mode<1 || mode>3) return eUnknownOption;
    for(long y=std::max(0L,t);y<std::min(b,m_iHeight);++y)
        for(long x=std::max(0L,l);x<std::min(r,m_iWidth);++x) {
            long long col=static_cast<long long>(x)-l,row=static_cast<long long>(y)-t;
            auto channel=[&](int first,int last) {
                if(mode==3) return int(((col^(h-row-1))*first)&255);
                long long extent=mode==1?w:h,pos=mode==1?col:row;
                return int((first*(extent-pos)+last*pos)/extent);
            };
            pixels[size_t(y)*m_iWidth+x]=RGB(channel(GetRValue(start),GetRValue(end)),
                channel(GetGValue(start),GetGValue(end)),channel(GetBValue(start),GetBValue(end)));
        }
    return eOK;
}
