// Native bitmap storage keeps plugin RGB values independent of the X visual.
// Included inside namespace mushworld after the original scripting return codes.
struct MiniPoint {long x,y; MiniPoint(long x=0,long y=0):x(x),y(y){}};
struct MiniRect {
    long left,top,right,bottom;
    MiniRect(long l=0,long t=0,long r=0,long b=0):left(l),top(t),right(r),bottom(b){}
};
#include "miniwindow_hotspot_types.h"
class CMiniWindow;
class MiniFont {
public:
    struct Metrics {
        long tmHeight=0,tmAscent=0,tmDescent=0,tmInternalLeading=0,tmExternalLeading=0;
        long tmAveCharWidth=0,tmMaxCharWidth=0,tmWeight=0,tmOverhang=0;
        long tmDigitizedAspectX=0,tmDigitizedAspectY=0,tmFirstChar=0,tmLastChar=0;
        long tmDefaultChar=0,tmBreakChar=32,tmItalic=0,tmUnderlined=0,tmStruckOut=0;
        long tmPitchAndFamily=0,tmCharSet=0;
    } metrics;
    CString face;
    virtual ~MiniFont()=default;
    virtual long text(CMiniWindow *,const char *,bool,MiniRect,COLORREF)=0;
};
using MiniBrush=std::function<long(long,long)>;
MiniBrush miniBrush(long pen,long brush,long pattern);
struct MiniMenuItem {
    enum Kind {Command, Separator, Submenu} kind;
    int parent, command;
    std::string text;
    bool checked=false, disabled=false;
};
struct MiniEdgePalette {
    COLORREF face=0xc0c0c0, highlight=0xffffff, shadow=0x808080, ink=0x000000;
};
class MiniDrawing {
public:
    virtual ~MiniDrawing()=default;
    virtual MiniEdgePalette edgePalette() const {return {};}
    virtual std::unique_ptr<MiniFont> font(const char *,double,bool,bool,bool,bool,short,short)=0;
    virtual int menu(long,long,int,const std::vector<MiniMenuItem> &)=0;
    virtual void strokePath(CMiniWindow &,const std::vector<MiniPoint> &,long,long,long)=0;
    virtual void shape(CMiniWindow &,short,MiniRect,MiniPoint,MiniPoint,long,long,long,const MiniBrush &)=0;
    virtual void line(CMiniWindow &,long,long,long,long,COLORREF,long,long)=0;
};
class CMiniWindow {
public:
    HotspotMap m_Hotspots;
    std::string m_sCallbackPlugin;
    long m_FlagsOnMouseDown=0;
    ~CMiniWindow(){for(auto &entry:m_Hotspots) delete entry.second;}
    long AddHotspot(WorldOptions *,LPCTSTR,string,long,long,long,long,LPCTSTR,LPCTSTR,LPCTSTR,LPCTSTR,LPCTSTR,LPCTSTR,long,long);
    long DeleteHotspot(LPCTSTR);
    long DeleteAllHotspots();
    void HotspotList(NativeStringVariant &);
    void HotspotInfo(LPCTSTR,long,NativeStringVariant &);
    long MoveHotspot(LPCTSTR,long,long,long,long);
    long HotspotTooltip(LPCTSTR,LPCTSTR);
    long DragHandler(WorldOptions *,LPCTSTR,string,LPCTSTR,LPCTSTR,long);
    long ScrollwheelHandler(WorldOptions *,LPCTSTR,string,LPCTSTR);
    MiniDrawing *drawing=nullptr;
    MiniPoint m_Location,m_last_mouseposition,m_client_mouseposition;
    long m_last_mouse_update=0;
    std::string m_sMouseOverHotspot,m_sMouseDownHotspot;
    std::time_t installed=std::time(nullptr);
    MiniRect m_rect;
    long m_iWidth=0,m_iHeight=0,m_iFlags=0,m_ZOrder=0;
    short m_iPosition=0;
    COLORREF m_iBackgroundColour=0;
    bool m_bShow=false,m_bTemporarilyHide=false,m_bExecutingScript=false;
    std::string m_sCreatingPlugin;
    std::vector<COLORREF> pixels;
    std::map<std::string,std::unique_ptr<MiniFont>> fonts;
    long GetWidth() const{return m_iWidth;}
    long GetHeight() const{return m_iHeight;}
    long GetFlags() const{return m_iFlags;}
    short GetPosition() const{return m_iPosition;}
    MiniPoint GetLocation() const{return m_Location;}
    bool GetShow() const{return m_bShow;}
    long FixRight(long r) const{return r<=0?m_iWidth+r:r;}
    long FixBottom(long b) const{return b<=0?m_iHeight+b:b;}
    void Create(long,long,long,long,short,long,COLORREF);
    long Resize(long,long,long);
    long Position(long,long,short,long);
    void Show(bool);
    long SetZOrder(long);
    long SetPixel(long,long,long);
    long GetPixel(long,long) const;
    long RectOp(short,long,long,long,long,long,long);
    long Line(long,long,long,long,long,long,long);
    struct Image {
        long bmWidth=0,bmHeight=0,bmWidthBytes=0;
        long bmBitsPixel=32;
        enum {bmType=0,bmPlanes=1};
        std::vector<unsigned char> alpha;
        std::vector<COLORREF> pixels;
    };
    std::map<std::string,Image> m_Images;
    long TransformImage(LPCTSTR,float,float,short,float,float,float,float);
    long CreateImage(LPCTSTR,long,long,long,long,long,long,long,long);
    long ImageOp(short,long,long,long,long,long,long,long,long,LPCTSTR,long,long);
    long CircleOp(short,long,long,long,long,long,long,long,long,long,long,long,long,long);
    CString Menu(long,long,LPCTSTR);
    long Bezier(LPCTSTR,long,long,long);
    long Polygon(LPCTSTR,long,short,long,long,long,BOOL,BOOL);
    long Arc(long,long,long,long,long,long,long,long,long,long,long);
    long BlendImage(LPCTSTR,long,long,long,long,short,double,long,long,long,long);
    long MergeImageAlpha(LPCTSTR,LPCTSTR,long,long,long,long,short,double,long,long,long,long);
    long Filter(long,long,long,long,short,double);
    long Gradient(long,long,long,long,long,long,short);
    long LoadImage(LPCTSTR,LPCTSTR);
    long LoadImageMemory(LPCTSTR,unsigned char *,size_t,bool);
    long DrawImageAlpha(LPCTSTR,long,long,long,long,double,long,long);
    long GetImageAlpha(LPCTSTR,long,long,long,long,long,long);
    long PaintImageAlpha(LPCTSTR,MiniRect,MiniPoint,double,bool);
    long ImageFromWindow(LPCTSTR,CMiniWindow *);
    long DrawImage(LPCTSTR,long,long,long,long,short,long,long,long,long);
    void ImageList(NativeStringVariant &);
    void ImageInfo(LPCTSTR,long,NativeStringVariant &);
    long Write(LPCTSTR);
    void Info(long,NativeStringVariant &);
    void FontList(NativeStringVariant &);
    void FontInfo(LPCTSTR,long,NativeStringVariant &);
    long Font(LPCTSTR,LPCTSTR,double,BOOL,BOOL,BOOL,BOOL,short,short);
    long Text(LPCTSTR,LPCTSTR,long,long,long,long,long,BOOL);
    long TextWidth(LPCTSTR,LPCTSTR,BOOL);
};
COLORREF sampleMiniImage(const CMiniWindow::Image &,double,double,double,double);
long WriteMiniBitmap(const CMiniWindow &,LPCTSTR,bool);
using MiniWindowMap=std::map<std::string,CMiniWindow *>;
using MiniWindowMapIterator=MiniWindowMap::iterator;
using MiniWindowOrder=std::vector<std::pair<std::string,CMiniWindow *>>;
struct OwnedMiniWindows : MiniWindowMap {
    ~OwnedMiniWindows(){for (auto &entry:*this) delete entry.second;}
};
