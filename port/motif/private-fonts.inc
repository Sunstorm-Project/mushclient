// Private font files belong to the worlds that registered them. Miniwindows
// keep a reference for as long as a face is in use.
struct PrivateFontFile {
    string path;
    std::vector<FT_Byte> bytes;
    struct Face {
        FT_Long index;
        string family;
        bool bold,italic;
        std::vector<FT_Pos> strikes;
    };
    std::vector<Face> faces;
};

class PrivateFonts {
    FT_Library library=nullptr;
    std::map<string,std::weak_ptr<PrivateFontFile>> files;
public:
    ~PrivateFonts(){if(library)FT_Done_FreeType(library);}

    using Files=std::vector<std::shared_ptr<PrivateFontFile>>;

    FT_Face open(const PrivateFontFile &file,FT_Long index) const{
        FT_Face face=nullptr;
        if(FT_New_Memory_Face(library,file.bytes.data(),file.bytes.size(),index,&face))return nullptr;
        // Legacy bitmap faces can have an untagged Windows character map.
        if(!face->charmap && face->num_charmaps)FT_Set_Charmap(face,face->charmaps[0]);
        return face;
    }

    long add(LPCTSTR name,Files &registered){
        using namespace mushworld;
        if(!*name)return eBadParameter;
        if(!library && FT_Init_FreeType(&library))return eNoSuchCommand;
        CString path=Make_Absolute_Path(name);
        for(const auto &file:registered)if(file->path==path.str())return eOK;
        for(auto it=files.begin();it!=files.end();){
            if(it->second.expired())it=files.erase(it);
            else ++it;
        }
        auto &slot=files[path.str()];
        auto file=slot.lock();
        if(!file){
            struct stat fileInfo{};
            if(stat(path,&fileInfo)!=0 || !S_ISREG(fileInfo.st_mode) ||
               fileInfo.st_size<=0 || fileInfo.st_size>std::numeric_limits<FT_Long>::max())
                return eFileNotFound;
            file=std::make_shared<PrivateFontFile>();
            file->path=path.str();
            std::ifstream stream(file->path,std::ios::binary);
            if(!stream)return eFileNotFound;
            file->bytes.resize(fileInfo.st_size);
            if(!stream.read(reinterpret_cast<char*>(file->bytes.data()),fileInfo.st_size))return eFileNotFound;
            FT_Long count=1;
            for(FT_Long index=0;index<count;++index){
                FT_Face face=open(*file,index);
                if(!face)continue;
                count=face->num_faces;
                if(face->family_name && *face->family_name){
                    PrivateFontFile::Face entry{index,face->family_name,
                        bool(face->style_flags&FT_STYLE_FLAG_BOLD),bool(face->style_flags&FT_STYLE_FLAG_ITALIC),{}};
                    if(!FT_IS_SCALABLE(face))
                        for(int strike=0;strike<face->num_fixed_sizes;++strike)
                            entry.strikes.push_back(face->available_sizes[strike].y_ppem);
                    file->faces.push_back(std::move(entry));
                }
                FT_Done_Face(face);
            }
            if(file->faces.empty())return eFileNotFound;
            slot=file;
        }
        if(std::find(registered.begin(),registered.end(),file)==registered.end())
            registered.push_back(std::move(file));
        return eOK;
    }

    void list(std::set<string> &families) const{
        for(const auto &entry:files)if(auto file=entry.second.lock())
            for(const auto &face:file->faces)families.insert(face.family);
    }

    std::pair<std::shared_ptr<PrivateFontFile>,FT_Face> match(const char *name,bool bold,bool italic,FT_Pos target) const{
        std::shared_ptr<PrivateFontFile> selected;
        FT_Long index=0;
        std::pair<int,FT_Pos> score{3,0};
        for(const auto &entry:files)if(auto file=entry.second.lock()){
            for(const auto &face:file->faces){
                if(strcasecmp(face.family.c_str(),name))continue;
                FT_Pos gap=face.strikes.empty()?0:std::numeric_limits<FT_Pos>::max();
                for(auto strike:face.strikes)gap=std::min(gap,std::abs(strike-target));
                const std::pair<int,FT_Pos> difference{int(bold!=face.bold)+int(italic!=face.italic),gap};
                if(difference<score){
                    selected=file;
                    index=face.index;
                    score=difference;
                }
            }
        }
        return {selected,selected?open(*selected,index):nullptr};
    }
};

PrivateFonts privateFonts;

class PrivateMiniFont : public mushworld::MiniFont {
    std::shared_ptr<PrivateFontFile> file;
    FT_Face font;
    static long pixels(FT_Pos value){return (value+32)>>6;}
public:
    PrivateMiniFont(std::shared_ptr<PrivateFontFile> owner,FT_Face handle,bool underline,bool strike,short charset,short pitch):
        file(std::move(owner)),font(handle){
        face=font->family_name;
        const auto &size=font->size->metrics;
        metrics.tmAscent=pixels(size.ascender);
        metrics.tmDescent=pixels(-size.descender);
        metrics.tmHeight=metrics.tmAscent+metrics.tmDescent;
        metrics.tmExternalLeading=std::max(0L,pixels(size.height)-metrics.tmHeight);
        metrics.tmMaxCharWidth=pixels(size.max_advance);
        metrics.tmAveCharWidth=FT_Load_Char(font,'x',FT_LOAD_DEFAULT)?metrics.tmMaxCharWidth:pixels(font->glyph->advance.x);
        metrics.tmWeight=(font->style_flags&FT_STYLE_FLAG_BOLD)?700:400;
        metrics.tmItalic=(font->style_flags&FT_STYLE_FLAG_ITALIC)!=0;
        metrics.tmUnderlined=underline;
        metrics.tmStruckOut=strike;
        metrics.tmPitchAndFamily=(pitch&0xf0)|(!FT_IS_FIXED_WIDTH(font));
        metrics.tmCharSet=charset;
        FT_UInt glyph=0;
        FT_ULong code=FT_Get_First_Char(font,&glyph);
        metrics.tmFirstChar=static_cast<long>(code);
        while(glyph){
            metrics.tmLastChar=static_cast<long>(code);
            code=FT_Get_Next_Char(font,code,&glyph);
        }
    }

    ~PrivateMiniFont() override {FT_Done_Face(font);}

    long text(mushworld::CMiniWindow *window,const char *bytes,bool unicode,
              mushworld::MiniRect box,COLORREF colour) override {
        const string text=unicode?bytes:encoding(bytes,nl_langinfo(CODESET),"UTF-8");
        int bad=0;
        if(_pcre_valid_utf(reinterpret_cast<const unsigned char*>(text.data()),text.size(),&bad)!=0)return -3;
        const unsigned char *reader=reinterpret_cast<const unsigned char*>(text.c_str());
        FT_Pos advance=0;
        FT_UInt previous=0;
        const long baseline=box.top+metrics.tmAscent;
        const auto point=[&](long x,long y){
            if(x>=box.left && x<box.right && y>=box.top && y<box.bottom)
                window->SetPixel(x,y,colour);
        };
        while(*reader){
            FT_ULong code=*reader++;
            if(code>=0x80){
                const unsigned extra=code<0xe0?1:code<0xf0?2:3;
                code&=(0x7f>>(extra+1));
                for(unsigned i=0;i<extra;++i)code=(code<<6)|(*reader++&0x3f);
            }
            const FT_UInt glyph=FT_Get_Char_Index(font,code);
            if(previous && glyph && FT_HAS_KERNING(font)){
                FT_Vector adjustment{};
                if(!FT_Get_Kerning(font,previous,glyph,FT_KERNING_DEFAULT,&adjustment))advance+=adjustment.x;
            }
            previous=glyph;
            const FT_Int32 flags=window?FT_LOAD_RENDER|FT_LOAD_TARGET_MONO:FT_LOAD_TARGET_MONO;
            if(FT_Load_Glyph(font,glyph,flags))continue;
            if(window && font->glyph->bitmap.pixel_mode==FT_PIXEL_MODE_MONO){
                const auto &bitmap=font->glyph->bitmap;
                const long left=box.left+pixels(advance)+font->glyph->bitmap_left;
                const long top=baseline-font->glyph->bitmap_top;
                for(unsigned row=0;row<bitmap.rows;++row){
                    auto data=bitmap.buffer+long(row)*bitmap.pitch;
                    for(unsigned col=0;col<bitmap.width;++col)
                        if(data[col/8]&(0x80>>(col%8)))point(left+col,top+row);
                }
            }
            advance+=font->glyph->advance.x;
        }
        const long width=pixels(advance);
        if(!window)return width;
        const long clipped=std::min(width,box.right-box.left);
        for(long x=box.left;x<box.left+clipped;++x){
            if(metrics.tmUnderlined)point(x,baseline+1);
            if(metrics.tmStruckOut)point(x,baseline-metrics.tmAscent/3);
        }
        return clipped;
    }
};
