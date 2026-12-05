// Preserve the Win32 script indices and report the corresponding X screen or
// Motif widget resource. Indices without a native equivalent return zero.
long scriptDeviceCaps(long index) const {
    Screen *screen=XtScreen(shell);
    const Visual *visual=DefaultVisualOfScreen(screen);
    const int depth=DefaultDepthOfScreen(screen);
    const bool indexed=(visual->c_class==PseudoColor || visual->c_class==GrayScale ||
                        visual->c_class==StaticColor || visual->c_class==StaticGray);
    switch(index){
    case 2: return 1; // raster display
    case 4: return WidthMMOfScreen(screen);
    case 6: return HeightMMOfScreen(screen);
    case 8:
    case 118: return WidthOfScreen(screen);
    case 10:
    case 117: return HeightOfScreen(screen);
    case 12: {
        int count=0,bits=depth;
        XPixmapFormatValues *formats=XListPixmapFormats(display,&count);
        for(int i=0;i<count;++i){
            if(formats[i].depth==depth){
                bits=formats[i].bits_per_pixel;
                break;
            }
        }
        if(formats)XFree(formats);
        return bits;
    }
    case 14: return 1;
    case 24: return indexed?visual->map_entries:-1;
    case 88:
    case 90: {
        const int pixels=index==88?WidthOfScreen(screen):HeightOfScreen(screen);
        const int mm=index==88?WidthMMOfScreen(screen):HeightMMOfScreen(screen);
        return mm>0?(254L*pixels+5L*mm)/(10L*mm):0;
    }
    case 104: return indexed?visual->map_entries:0;
    case 108: return indexed?3*visual->bits_per_rgb:depth;
    default: return 0;
    }
}

long scriptSystemMetric(long index) const {
    Screen *screen=XtScreen(shell);
    const auto dimension=[](Widget widget,const char *resource){
        Dimension value=0;
        if(widget)XtVaGetValues(widget,resource,&value,NULL);
        return value;
    };
    switch(index){
    case 0:
    case 16:
    case 78: return WidthOfScreen(screen);
    case 1:
    case 17:
    case 79: return HeightOfScreen(screen);
    case 2:
    case 20: return dimension(bar,XmNwidth);
    case 3:
    case 21: {
        Widget horizontal=nullptr;
        if(input)XtVaGetValues(XtParent(input),XmNhorizontalScrollBar,&horizontal,NULL);
        return dimension(horizontal,XmNheight);
    }
    case 15: return dimension(menuBar,XmNheight);
    case 19:
    case 23:
    case 43: {
        unsigned char buttons[256]{};
        const int count=XGetPointerMapping(display,buttons,sizeof(buttons));
        if(index==43)return count;
        if(index==23)return count>=3 && buttons[0]==3 && buttons[2]==1;
        return count>0;
    }
    case 45:
    case 46: return dimension(form,XmNshadowThickness);
    case 80:
    case 81: return 1; // one X screen is represented by this window
    default: return 0;
    }
}

long scriptSystemColour(long index) const {
    const auto widgetColour=[this](Widget widget,const char *resource) -> long {
        if(!widget)return 0;
        XColor colour{};
        Colormap map=DefaultColormapOfScreen(XtScreen(widget));
        XtVaGetValues(widget,resource,&colour.pixel,XmNcolormap,&map,NULL);
        XQueryColor(display,map,&colour);
        return RGB(colour.red>>8,colour.green>>8,colour.blue>>8);
    };
    switch(index){
    case 0: return widgetColour(bar,XmNtroughColor);
    case 4: return widgetColour(menuBar,XmNbackground);
    case 5: return widgetColour(input,XmNbackground);
    case 7: return widgetColour(menuBar,XmNforeground);
    case 8: return widgetColour(input,XmNforeground);
    case 12:
    case 15: return widgetColour(form,XmNbackground);
    case 13: return widgetColour(input,XmNforeground);
    case 14: return widgetColour(input,XmNbackground);
    case 16:
    case 21: return widgetColour(form,XmNbottomShadowColor);
    case 18: return widgetColour(form,XmNforeground);
    case 20:
    case 22: return widgetColour(form,XmNtopShadowColor);
    default: return 0;
    }
}
