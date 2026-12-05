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
// Draw the original DrawEdge flags into the miniwindow's RGB backing store.
// BF_ADJUST has no observable output in this API, since the input rectangle is by value.
static long drawMiniEdge(CMiniWindow &window,MiniRect rect,long style,long flags){
    enum Border {Left=1,Top=2,Right=4,Bottom=8,Diagonal=0x10,
        Middle=0x0800,Soft=0x1000,Flat=0x4000,Mono=0x8000};
    if((style!=5 && style!=6 && style!=9 && style!=10) || (flags&0xff)>0x1f)
        return eBadParameter;
    if(rect.left>=rect.right || rect.top>=rect.bottom)return eOK;
    const auto palette=window.drawing?window.drawing->edgePalette():MiniEdgePalette{};
    const auto mix=[](COLORREF a,COLORREF b){
        return ((a&0xfefefe)>>1)+((b&0xfefefe)>>1)+(a&b&0x010101);
    };
    const COLORREF light=mix(palette.face,palette.highlight);
    const COLORREF dark=mix(palette.shadow,palette.ink);
    const COLORREF middle=flags&Mono?palette.highlight:palette.face;
    struct Shades {COLORREF topLeft,bottomRight;};
    const auto shades=[&](bool outer,bool raised)->Shades{
        if(flags&Mono){
            const auto colour=outer?palette.ink:palette.highlight;
            return {colour,colour};
        }
        if(flags&Flat){
            const auto colour=outer?palette.shadow:palette.face;
            return {colour,colour};
        }
        if(raised){
            const auto leading=(outer==bool(flags&Soft))?palette.highlight:light;
            return {leading,outer?dark:palette.shadow};
        }
        const auto leading=(outer==bool(flags&Soft))?dark:palette.shadow;
        return {leading,outer?palette.highlight:light};
    };
    const Shades outer=shades(true,style&1);
    const Shades inner=shades(false,style&4);
    const auto fill=[&](MiniRect area,COLORREF colour){
        const long left=std::max(0L,area.left), right=std::min(area.right,window.m_iWidth);
        if(left>=right)return;
        for(long y=std::max(0L,area.top);y<std::min(area.bottom,window.m_iHeight);++y)
            for(long x=left;x<right;++x)window.SetPixel(x,y,colour);
    };
    if(flags&Diagonal){
        // Sample along the longer axis so every step covers one pixel.
        const bool descending=bool(flags&Top)==bool(flags&Left);
        const bool bottom=flags&Bottom;
        const auto first=bottom?outer.bottomRight:outer.topLeft;
        const auto second=bottom?inner.bottomRight:inner.topLeft;
        const double dx=double(rect.right)-rect.left-1,dy=double(rect.bottom)-rect.top-1;
        for(long y=std::max(0L,rect.top);y<std::min(rect.bottom,window.m_iHeight);++y)
            for(long x=std::max(0L,rect.left);x<std::min(rect.right,window.m_iWidth);++x){
                double distance;
                if(dx>=dy){
                    const double projected=dx==0?0:(double(x)-rect.left)*dy/dx;
                    distance=double(y)-rect.top-std::floor((descending?projected:dy-projected)+0.5);
                }else{
                    const double projected=(double(y)-rect.top)*dx/dy;
                    distance=double(x)-rect.left-std::floor((descending?projected:dx-projected)+0.5);
                    if(descending)distance=-distance;
                }
                if(bottom)distance=-distance;
                if(distance==0)window.SetPixel(x,y,first);
                else if(distance==1)window.SetPixel(x,y,second);
                else if(distance>1 && (flags&Middle))window.SetPixel(x,y,middle);
            }
        return eOK;
    }
    for(const auto &layer:{outer,inner}){
        if(rect.left>=rect.right || rect.top>=rect.bottom)return eOK;
        if(flags&Right)fill({rect.right-1,rect.top,rect.right,rect.bottom},layer.bottomRight);
        if(flags&Bottom)fill({rect.left,rect.bottom-1,rect.right,rect.bottom},layer.bottomRight);
        if(flags&Left)fill({rect.left,rect.top,rect.left+1,rect.bottom},layer.topLeft);
        if(flags&Top)fill({rect.left,rect.top,rect.right,rect.top+1},layer.topLeft);
        rect.left+=bool(flags&Left);
        rect.top+=bool(flags&Top);
        rect.right-=bool(flags&Right);
        rect.bottom-=bool(flags&Bottom);
    }
    if(flags&Middle)fill(rect,middle);
    return eOK;
}
long CMiniWindow::RectOp(short action,long l,long t,long r,long b,long colour1,long colour2) {
    r=FixRight(r); b=FixBottom(b);
    if(action==5)return drawMiniEdge(*this,{l,t,r,b},colour1,colour2);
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
COLORREF sampleMiniImage(const CMiniWindow::Image &image,double x0,double y0,double x1,double y1) {
    // At extreme magnification both bounds can round to the same coordinate.
    if(x0==x1) { x0=std::floor(x0); x1=x0+1; }
    if(y0==y1) { y0=std::floor(y0); y1=y0+1; }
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

long CMiniWindow::CreateImage(LPCTSTR id,long r1,long r2,long r3,long r4,long r5,long r6,long r7,long r8) try {
    long rows[]={r1,r2,r3,r4,r5,r6,r7,r8};
    Image image;
    image.bmWidth=image.bmHeight=8;image.bmWidthBytes=2;image.bmBitsPixel=1;
    image.pixels.resize(64);
    for(int y=0;y<8;++y) for(int x=0;x<8;++x)
        image.pixels[y*8+x]=(rows[y]&(128>>x))?0xffffff:0;
    m_Images[id]=std::move(image);
    return eOK;
} catch(const std::bad_alloc &) {return eBadParameter;}

long CMiniWindow::TransformImage(LPCTSTR id,float left,float top,short mode,float xx,float xy,float yx,float yy) {
    auto it=m_Images.find(id);
    if(it==m_Images.end()) return eImageNotInstalled;
    const auto &image=it->second;
    if(image.pixels.empty()) return eOK;
    double determinant=double(xx)*yy-double(xy)*yx;
    if((mode!=1 && mode!=3) || !std::isfinite(left) || !std::isfinite(top) ||
       !std::isfinite(determinant) || determinant==0) return eBadParameter;
    double dx=double(xx)*image.bmWidth,ex=double(xy)*image.bmHeight;
    double dy=double(yx)*image.bmWidth,ey=double(yy)*image.bmHeight;
    auto bound=[](double v,long size){return long(std::clamp(v,0.0,double(size)));};
    long x0=bound(std::floor(left+std::min(0.,dx)+std::min(0.,ex)),m_iWidth);
    long x1=bound(std::ceil(left+std::max(0.,dx)+std::max(0.,ex)),m_iWidth);
    long y0=bound(std::floor(top+std::min(0.,dy)+std::min(0.,ey)),m_iHeight);
    long y1=bound(std::ceil(top+std::max(0.,dy)+std::max(0.,ey)),m_iHeight);
    for(long y=y0;y<y1;++y) for(long x=x0;x<x1;++x) {
        double u=double(x)+0.5-left,v=double(y)+0.5-top;
        double sx=(yy*u-xy*v)/determinant,sy=(xx*v-yx*u)/determinant;
        if(sx<0 || sx>=image.bmWidth || sy<0 || sy>=image.bmHeight) continue;
        COLORREF colour=image.pixels[size_t(sy)*image.bmWidth+long(sx)];
        if(mode==3 && colour==image.pixels.front()) continue;
        if(mode==1 && xy==0 && yx==0 && (std::abs(xx)<1 || std::abs(yy)<1)) {
            double rx=0.5/std::abs(double(xx)),ry=0.5/std::abs(double(yy));
            colour=sampleMiniImage(image,std::max(0.,sx-rx),std::max(0.,sy-ry),
                                   std::min(double(image.bmWidth),sx+rx),std::min(double(image.bmHeight),sy+ry));
        }
        pixels[size_t(y)*m_iWidth+x]=colour;
    }
    return eOK;
}
long CMiniWindow::ImageOp(short action,long l,long t,long r,long b,long pen,long style,long width,
                          long brush,LPCTSTR id,long ew,long eh) {
    auto it=m_Images.find(id);
    if(it==m_Images.end()) return eImageNotInstalled;
    if(ValidatePenStyle(style,width)) return ePenStyleNotValid;
    if(action<1 || action>3) return eUnknownOption;
    const auto &image=it->second;
    if(drawing && !image.pixels.empty())
        drawing->shape(*this,action,{l,t,FixRight(r),FixBottom(b)},{ew,eh},{},pen,style,width,
            [&](long x,long y)->long {
                auto c=image.pixels[size_t(y%image.bmHeight)*image.bmWidth+x%image.bmWidth];
                if(image.bmBitsPixel==1) return (c?pen:brush)&0xffffff;
                return c;
            });
    return eOK;
}
MiniBrush miniBrush(long pen,long brush,long pattern) {
    if(pattern==1) return {};
    return [=](long x,long y)->long {
        if(!pattern) return brush&0xffffff;
        static const unsigned char rows[][8]={
#include "miniwindow_patterns.inc"
        };
        bool stroke;
        x%=8;y%=8;
        switch(pattern) {
            case 2: stroke=y==0;break;
            case 3: stroke=x==0;break;
            case 4: stroke=(x+y)%8==0;break;
            case 5: stroke=x==y;break;
            case 6: stroke=x==0 || y==0;break;
            case 7: stroke=x==y || (x+y)%8==0;break;
            default: stroke=(rows[pattern-8][7-y]&(128>>x))!=0;
        }
        return stroke?(pen&0xffffff):brush;
    };
}
long CMiniWindow::CircleOp(short action,long l,long t,long r,long b,long pen,long style,long width,
                           long brush,long pattern,long x1,long y1,long x2,long y2) {
    if(ValidatePenStyle(style,width)) return ePenStyleNotValid;
    if(pattern<0 || pattern>12) return eBrushStyleNotValid;
    if(action<1 || action>5) return eUnknownOption;
    if(!drawing)return eOK;
    auto fill=miniBrush(pen,brush,pattern);
    drawing->shape(*this,action,{l,t,FixRight(r),FixBottom(b)},{x1,y1},{x2,y2},pen,style,width,fill);
    return eOK;
}
long CMiniWindow::Arc(long l,long t,long r,long b,long x1,long y1,long x2,long y2,long pen,long style,long width) {
    if(ValidatePenStyle(style,width)) return ePenStyleNotValid;
    if(drawing) drawing->shape(*this,6,{l,t,FixRight(r),FixBottom(b)},{x1,y1},
                               {FixRight(x2),FixBottom(y2)},pen,style,width,{});
    return eOK;
}

// Scan the closed outline at pixel centres with the requested GDI fill rule.
static void drawMiniPolygon(CMiniWindow &window,std::vector<MiniPoint> &points,long pen,long style,long width,
                            long colour,long pattern,bool close,bool winding) {
    if(close && pattern!=1) {
        auto brush=miniBrush(pen,colour,pattern);
        long top=window.m_iHeight,bottom=0;
        for(auto p:points){top=std::min(top,p.y);bottom=std::max(bottom,p.y);}
        std::vector<std::pair<double,int>> crossings;
        for(long y=std::max(0L,top);y<std::min(window.m_iHeight,bottom);++y) {
            crossings.clear();
            auto a=points.back();
            for(auto b:points) {
                if((a.y<=y && y<b.y) || (b.y<=y && y<a.y)) {
                    double x=a.x+(y+0.5-a.y)*(double(b.x)-a.x)/(double(b.y)-a.y);
                    crossings.emplace_back(x,b.y>a.y?1:-1);
                }
                a=b;
            }
            std::sort(crossings.begin(),crossings.end());
            int level=0;
            long start=0;
            for(auto crossing:crossings) {
                long end=long(std::clamp(std::ceil(crossing.first-0.5),0.,double(window.m_iWidth)));
                if(level) for(long x=start;x<end;++x) {
                    long pixel=brush(x,y);
                    if(pixel>=0) window.SetPixel(x,y,pixel);
                }
                level=winding?level+crossing.second:!level;
                start=end;
            }
        }
    }
    if(window.drawing && (style&PS_STYLE_MASK)!=PS_NULL) {
        if(close) points.push_back(points.front());
        window.drawing->strokePath(window,points,pen,style,width);
    }
}

struct CurvePoint {double x,y;};
static CurvePoint midpoint(CurvePoint a,CurvePoint b){return {(a.x+b.x)/2,(a.y+b.y)/2};}
static void flattenCubic(CurvePoint a,CurvePoint b,CurvePoint c,CurvePoint d,std::vector<MiniPoint> &out) {
    // Bound the distance from the cubic to its linearly parameterized chord.
    double bx=b.x-(2*a.x+d.x)/3,by=b.y-(2*a.y+d.y)/3;
    double cx=c.x-(a.x+2*d.x)/3,cy=c.y-(a.y+2*d.y)/3;
    if(std::max(bx*bx+by*by,cx*cx+cy*cy)<=0.0625) {
        MiniPoint end(std::lround(d.x),std::lround(d.y));
        if(out.back().x!=end.x || out.back().y!=end.y) out.push_back(end);
        return;
    }
    auto ab=midpoint(a,b),bc=midpoint(b,c),cd=midpoint(c,d);
    auto left=midpoint(ab,bc),right=midpoint(bc,cd),middle=midpoint(left,right);
    flattenCubic(a,ab,left,middle,out);
    flattenCubic(middle,right,cd,d,out);
}
static void drawMiniBezier(CMiniWindow &window,const std::vector<MiniPoint> &points,long pen,long style,long width) {
    if((style&PS_STYLE_MASK)==PS_NULL) return;
    std::vector<MiniPoint> path{points.front()};
    auto at=[&](size_t i){return CurvePoint{double(points[i].x),double(points[i].y)};};
    for(size_t i=0;i+3<points.size();i+=3) flattenCubic(at(i),at(i+1),at(i+2),at(i+3),path);
    if(path.size()>1) window.drawing->strokePath(window,path,pen,style,width);
}

static CString trackMiniMenu(MiniDrawing *drawing,long x,long y,int align,const std::vector<string> &tokens,bool numbered,int limit) {
    if(!drawing) return {};
    std::vector<MiniMenuItem> items;
    std::vector<string> choices;
    int parent=-1;
    for(const auto &token:tokens) {
        if(token.empty() || token=="-") {
            items.push_back({MiniMenuItem::Separator,parent,0,{}});
        } else if(token[0]=='>') {
            items.push_back({MiniMenuItem::Submenu,parent,0,token.substr(1)});
            parent=int(items.size()-1);
        } else if(token[0]=='<') {
            if(parent>=0) parent=items[parent].parent;
        } else {
            MiniMenuItem item{MiniMenuItem::Command,parent,0,{}};
            size_t start=0;
            while(start<token.size() && (token[start]=='+' || token[start]=='^')) {
                if(token[start++]=='^') item.disabled=true; else item.checked=true;
            }
            item.text=token.substr(start);
            if(!item.disabled) {
                choices.push_back(item.text);
                item.command=int(choices.size());
            }
            items.push_back(item);
            if(int(choices.size())>=limit) break;
        }
    }
    if(items.empty()) return {};
    int selected=drawing->menu(x,y,align,items);
    if(selected<=0 || size_t(selected)>choices.size()) return {};
    return CString((numbered?std::to_string(selected):choices[selected-1]).c_str());
}
