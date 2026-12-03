// Replace the Windows DIB readback with rows from the miniwindow's RGB bitmap.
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
}
