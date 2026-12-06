// Background and foreground bitmaps use the original DrawImage placement modes.
struct OutputImageCache {
    std::shared_ptr<const mushworld::CMiniWindow::Image> source;
    std::unique_ptr<XImage,void (*)(XImage *)> bitmap{nullptr,[](XImage *image){XDestroyImage(image);}};
    Dimension width=0,height=0,frameWidth=0,frameHeight=0;
    short mode=-1;
    int x=0,y=0;
};

void paintOutputImage(const std::shared_ptr<const mushworld::CMiniWindow::Image> &source,
                      short mode,OutputImageCache &cache,Widget draw,Widget form,GC gc){
    if(!source){
        cache.bitmap.reset();
        cache.source.reset();
        return;
    }

    Dimension width,height,frameWidth,frameHeight;
    XtVaGetValues(draw,XmNwidth,&width,XmNheight,&height,NULL);
    XtVaGetValues(form,XmNwidth,&frameWidth,XmNheight,&frameHeight,NULL);
    const Window target=XtWindow(draw);
    if(!cache.bitmap || cache.source!=source || cache.mode!=mode ||
       cache.width!=width || cache.height!=height ||
       cache.frameWidth!=frameWidth || cache.frameHeight!=frameHeight){
        cache.bitmap.reset();
        cache.source=source;
        cache.mode=mode;
        cache.width=width;cache.height=height;
        cache.frameWidth=frameWidth;cache.frameHeight=frameHeight;

        const auto &image=*source;
        const bool stretch=mode<=3,tile=mode==13;
        long left=0,top=0;
        long imageWidth=image.bmWidth,imageHeight=image.bmHeight;
        if(stretch){
            imageWidth=mode<2?width:frameWidth;
            imageHeight=mode<2?height:frameHeight;
            if(mode==1 || mode==3)imageWidth=long(double(image.bmWidth)*imageHeight/image.bmHeight);
        }else if(tile){
            imageWidth=width;imageHeight=height;
        }else{
            if(mode==6 || mode==7 || mode==8)left=long(width)-imageWidth;
            if(mode==5 || mode==9 || mode==12)left=(long(width)-imageWidth)/2;
            if(mode>=8 && mode<=10)top=long(height)-imageHeight;
            if(mode==7 || mode==11 || mode==12)top=(long(height)-imageHeight)/2;
        }
        const long x=std::max(0L,left),y=std::max(0L,top);
        const long w=std::min(long(width),left+imageWidth)-x;
        const long h=std::min(long(height),top+imageHeight)-y;
        if(w<=0 || h<=0)return;
        XWindowAttributes attributes{};
        if(!XGetWindowAttributes(display,target,&attributes))return;
        cache.bitmap.reset(XCreateImage(display,attributes.visual,attributes.depth,ZPixmap,0,nullptr,w,h,32,0));
        if(!cache.bitmap)return;
        auto *bitmap=cache.bitmap.get();
        bitmap->data=static_cast<char*>(calloc(h,bitmap->bytes_per_line));
        if(!bitmap->data){cache.bitmap.reset();return;}
        cache.x=x;cache.y=y;
        const double sx=double(image.bmWidth)/imageWidth,sy=double(image.bmHeight)/imageHeight;
        struct SampleRange {double begin,end;};
        vector<SampleRange> columns;
        if(stretch){
            columns.reserve(w);
            for(long col=0;col<w;++col){
                const long destinationX=x-left+col;
                columns.push_back({destinationX*sx,std::min(double(image.bmWidth),(destinationX+1)*sx)});
            }
        }
        long previousSourceRow=-1;
        for(long row=0;row<h;++row){
            const long destinationY=y-top+row;
            const double y0=destinationY*sy,y1=std::min(double(image.bmHeight),(destinationY+1)*sy);
            const long sourceY=stretch?long(y0):destinationY%image.bmHeight;
            const bool singleSourceRow=!stretch || y1<=sourceY+1;
            char *line=bitmap->data+row*bitmap->bytes_per_line;
            // Identical stretched rows can reuse their native pixel values.
            if(singleSourceRow && sourceY==previousSourceRow){
                std::memcpy(line,line-bitmap->bytes_per_line,bitmap->bytes_per_line);
                continue;
            }
            previousSourceRow=singleSourceRow?sourceY:-1;
            const COLORREF *sourceLine=image.pixels.data()+size_t(sourceY)*image.bmWidth;
            for(long col=0;col<w;++col){
                COLORREF colour;
                if(stretch){
                    const auto &bounds=columns[col];
                    const long sourceX=long(bounds.begin);
                    colour=singleSourceRow && bounds.end<=sourceX+1?sourceLine[sourceX]:
                        mushworld::sampleMiniImage(image,bounds.begin,y0,bounds.end,y1);
                }else{
                    colour=sourceLine[(x-left+col)%image.bmWidth];
                }
                const auto pixel=outputColours->pixel(colour);
                if(bitmap->bits_per_pixel==8)line[col]=static_cast<unsigned char>(pixel);
                else XPutPixel(bitmap,col,row,pixel);
            }
        }
    }
    if(cache.bitmap)XPutImage(display,target,gc,cache.bitmap.get(),0,0,cache.x,cache.y,
                              cache.bitmap->width,cache.bitmap->height);
}

OutputImageCache outputBackground,outputForeground;
