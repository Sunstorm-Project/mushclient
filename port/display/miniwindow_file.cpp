// Replace the Windows DIB readback with rows from the miniwindow's RGB bitmap.
#include <SDL2/SDL_surface.h>
#include "../xml/world.h"
#include <png.h>
#include <cstdio>

namespace mushworld {
static void storeLE32(unsigned char *dest,std::uint32_t value) {
    for(unsigned i=0;i<4;++i) dest[i]=static_cast<unsigned char>(value>>(8*i));
}
static void encodeRow(const CMiniWindow &window,long y,unsigned char *row,bool bgr) {
    const COLORREF *source=window.pixels.data()+size_t(y)*window.GetWidth();
    for(long x=0;x<window.GetWidth();++x,row+=3) {
        row[bgr?2:0]=GetRValue(source[x]);
        row[1]=GetGValue(source[x]);
        row[bgr?0:2]=GetBValue(source[x]);
    }
}
static bool writeBmp(FILE *file,const CMiniWindow &window,std::vector<unsigned char> &row) {
    const unsigned long long imageSize=(unsigned long long)row.size()*window.GetHeight();
    if(imageSize>UINT32_MAX-54) return false;
    unsigned char header[54]{};
    header[0]='B';header[1]='M';
    storeLE32(header+2,54+imageSize);storeLE32(header+10,54);storeLE32(header+14,40);
    storeLE32(header+18,window.GetWidth());storeLE32(header+22,window.GetHeight());
    header[26]=1;header[28]=24;storeLE32(header+34,imageSize);
    if(fwrite(header,1,sizeof header,file)!=sizeof header) return false;
    for(long y=window.GetHeight();y-->0;) {
        encodeRow(window,y,row.data(),true);
        if(fwrite(row.data(),1,row.size(),file)!=row.size()) return false;
    }
    return true;
}
static bool writePng(FILE *file,const CMiniWindow &window,unsigned char *row) {
    auto png=png_create_write_struct(PNG_LIBPNG_VER_STRING,nullptr,nullptr,nullptr);
    if(!png) return false;
    auto info=png_create_info_struct(png);
    if(!info){png_destroy_write_struct(&png,nullptr);return false;}
    if(setjmp(png_jmpbuf(png))){png_destroy_write_struct(&png,&info);return false;}
    png_init_io(png,file);
    png_set_IHDR(png,info,window.GetWidth(),window.GetHeight(),8,PNG_COLOR_TYPE_RGB,
                 PNG_INTERLACE_NONE,PNG_COMPRESSION_TYPE_DEFAULT,PNG_FILTER_TYPE_DEFAULT);
    png_write_info(png,info);
    for(long y=0;y<window.GetHeight();++y) {
        encodeRow(window,y,row,false);
        png_write_row(png,row);
    }
    png_write_end(png,info);
    png_destroy_write_struct(&png,&info);
    return true;
}
long WriteMiniBitmap(const CMiniWindow &window,LPCTSTR filename,bool png) {
    if(window.GetWidth()<=0 || window.GetHeight()<=0) return eLogFileBadWrite;
    if(size_t(window.GetWidth())>(std::vector<unsigned char>().max_size()-3)/3) return eLogFileBadWrite;
    std::vector<unsigned char> row;
    try {row.resize((size_t(window.GetWidth())*3+3)&~size_t(3));}
    catch(const std::bad_alloc &){return eLogFileBadWrite;}
    FILE *file=fopen(filename,"wb");
    if(!file) return eCouldNotOpenFile;
    bool ok=png?writePng(file,window,row.data()):writeBmp(file,window,row);
    if(fclose(file)!=0) ok=false;
    return ok?eOK:eLogFileBadWrite;
}

static bool allocateImage(CMiniWindow::Image &image,long width,long height,int depth) {
    if(width<=0 || height<=0 || depth<=0 || depth>32) return false;
    const long long pitch=((static_cast<long long>(width)*depth+31)/32)*4;
    if(pitch>LONG_MAX || size_t(width)>image.pixels.max_size()/size_t(height)) return false;
    image.bmWidth=width; image.bmHeight=height;
    image.bmWidthBytes=long(pitch); image.bmBitsPixel=depth;
    image.pixels.resize(size_t(width)*height);
    if(depth==32) image.alpha.resize(image.pixels.size());
    return true;
}

struct PngInput {
    const unsigned char *next;
    size_t remaining;
};

static void readPngBytes(png_structp png,png_bytep bytes,png_size_t count) {
    auto &input=*static_cast<PngInput *>(png_get_io_ptr(png));
    if(count>input.remaining) png_error(png,"Incomplete PNG");
    memcpy(bytes,input.next,count);
    input.next+=count; input.remaining-=count;
}

struct PngReader {
    png_structp png=png_create_read_struct(PNG_LIBPNG_VER_STRING,nullptr,nullptr,nullptr);
    png_infop info=png?png_create_info_struct(png):nullptr;
    ~PngReader(){if(png) png_destroy_read_struct(&png,&info,nullptr);}
};

static bool decodePng(CMiniWindow::Image &image,FILE *file,PngInput *input,bool swapAlpha) {
    PngReader reader;
    if(!reader.info || setjmp(png_jmpbuf(reader.png))) return false;
    if(file) png_init_io(reader.png,file);
    else png_set_read_fn(reader.png,input,readPngBytes);
    png_read_png(reader.png,reader.info,PNG_TRANSFORM_STRIP_16|PNG_TRANSFORM_EXPAND,nullptr);
    auto rows=png_get_rows(reader.png,reader.info);
    int type=png_get_color_type(reader.png,reader.info);
    bool colour=(type&PNG_COLOR_MASK_COLOR)!=0, alpha=(type&PNG_COLOR_MASK_ALPHA)!=0;
    long width=png_get_image_width(reader.png,reader.info),height=png_get_image_height(reader.png,reader.info);
    if(!allocateImage(image,width,height,alpha?32:24)) return false;
    for(long y=0;y<height;++y) {
        const unsigned char *pixel=rows[y];
        for(long x=0;x<width;++x) {
            unsigned r=*pixel++,g=colour?*pixel++:r,b=colour?*pixel++:r;
            size_t index=size_t(y)*width+x;
            if(alpha) {
                unsigned a=*pixel++;
                // Upstream optionally swaps BGRA to ABGR before GDI sees the bytes.
                if(swapAlpha){image.alpha[index]=r;r=g;g=b;b=a;}
                else image.alpha[index]=a;
            }
            image.pixels[index]=RGB(r,g,b);
        }
    }
    return true;
}

static bool decodeBmp(CMiniWindow::Image &image,FILE *file) {
    unsigned char header[30];
    if(fread(header,1,sizeof header,file)!=sizeof header || fseek(file,0,SEEK_SET)!=0) return false;
    const int offset=header[14]==12 && !header[15] && !header[16] && !header[17]?24:28;
    const int depth=header[offset]+256*header[offset+1];
    SDL_RWops *input=SDL_RWFromFP(file,SDL_FALSE);
    if(!input) return false;
    using Surface=std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)>;
    Surface source(SDL_LoadBMP_RW(input,1),SDL_FreeSurface);
    if(!source || !allocateImage(image,source->w,source->h,depth)) return false;
    Surface rgba(SDL_ConvertSurfaceFormat(source.get(),SDL_PIXELFORMAT_RGBA32,0),SDL_FreeSurface);
    if(!rgba) return false;
    for(int y=0;y<rgba->h;++y) {
        auto pixel=static_cast<unsigned char *>(rgba->pixels)+size_t(y)*rgba->pitch;
        for(int x=0;x<rgba->w;++x,pixel+=4) {
            size_t index=size_t(y)*rgba->w+x;
            image.pixels[index]=RGB(pixel[0],pixel[1],pixel[2]);
            if(depth==32) image.alpha[index]=pixel[3];
        }
    }
    return true;
}

static long loadBitmap(CMiniWindow::Image &image,LPCTSTR filename,bool outputLayer) {
    CString name=filename;
    name.TrimLeft();name.TrimRight();
    if(name.IsEmpty()) return eOK;
    const bool png=name.Right(4).CompareNoCase(".png")==0;
    if(name.GetLength()<5 || (!png && name.Right(4).CompareNoCase(".bmp")!=0)) return eBadParameter;
    std::unique_ptr<FILE,decltype(&fclose)> file(fopen(filename,"rb"),fclose);
    if(!file) {
        if(png || errno==ENOENT) return eFileNotFound;
        return outputLayer?eCouldNotOpenFile:eUnableToLoadImage;
    }
    if(!(png?decodePng(image,file.get(),nullptr,false):decodeBmp(image,file.get())))
        return outputLayer && !png?eCouldNotOpenFile:eUnableToLoadImage;
    return eOK;
}

long CMiniWindow::LoadImage(LPCTSTR id,LPCTSTR filename) try {
    m_Images.erase(id);
    Image image;
    const long result=loadBitmap(image,filename,false);
    if(result==eOK && !image.pixels.empty())m_Images[id]=std::move(image);
    return result;
} catch(const std::bad_alloc &) {return eUnableToLoadImage;}

long WorldOptions::setOutputImage(LPCTSTR filename,short mode,bool foreground) try {
    if(mode<0 || mode>13)return eBadParameter;
    auto &layer=foreground?foregroundImage:backgroundImage;
    auto &name=foreground?m_strForegroundImageName:m_strBackgroundImageName;
    auto &position=foreground?m_iForegroundMode:m_iBackgroundMode;
    layer.reset();
    name.Empty();
    Repaint();
    auto image=std::make_shared<CMiniWindow::Image>();
    const long result=loadBitmap(*image,filename,true);
    if(result==eOK && !image->pixels.empty()){
        layer=std::move(image);
        name=filename;
        position=mode;
        Repaint();
    }
    return result;
} catch(const std::bad_alloc &) {return eUnableToLoadImage;}

long WorldOptions::SetBackgroundImage(LPCTSTR filename,short mode) {
    return setOutputImage(filename,mode,false);
}

long WorldOptions::SetForegroundImage(LPCTSTR filename,short mode) {
    return setOutputImage(filename,mode,true);
}

long CMiniWindow::LoadImageMemory(LPCTSTR id,unsigned char *bytes,size_t size,bool swapAlpha) try {
    m_Images.erase(id);
    if(size<8 || png_sig_cmp(bytes,0,8)) return eUnableToLoadImage;
    PngInput input{bytes,size};
    Image image;
    if(!decodePng(image,nullptr,&input,swapAlpha)) return eUnableToLoadImage;
    m_Images[id]=std::move(image);
    return eOK;
} catch(const std::bad_alloc &) {return eUnableToLoadImage;}
}
