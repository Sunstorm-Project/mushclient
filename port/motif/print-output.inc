// Build a native PostScript job from the retained output and ANSI print styles.
string printDocument(bool selected){
    const auto selection=selected?selectedOutputRange():std::nullopt;
    const long count=world->GetLinesInBufferCount();
    if(!count || (selected && !selection))return {};
    const int first=selection?selection->first.row:0;
    const int last=selection?selection->second.row:int(count)-1;
    const double left=printLeftMargin*72.0/25.4;
    const double top=792-printTopMargin*72.0/25.4;
    const int spacing=printFontSize;
    const int rowsPerPage=std::max(1,std::min(printLinesPerPage,int(top/spacing))-4);
    std::ostringstream job;
    job<<"%!PS-Adobe-3.0\n%%Pages: "<<(last-first+rowsPerPage)/rowsPerPage
       <<"\n%%BoundingBox: 0 0 612 792\n%%EndComments\n"
       <<"/F {/base exch def /name exch def base findfont dup length dict begin "
         "{1 index /FID ne {def} {pop pop} ifelse} forall "
         "/Encoding ISOLatin1Encoding def currentdict end name exch definefont pop} bind def\n"
       <<"/MC /Courier F /MCB /Courier-Bold F /MCI /Courier-Oblique F /MCBI /Courier-BoldOblique F\n";
    auto text=[&](const string &value,int flags){
        const char *font=(flags&FONT_BOLD)?((flags&FONT_ITALIC)?"MCBI":"MCB"):((flags&FONT_ITALIC)?"MCI":"MC");
        job<<'/'<<font<<" findfont "<<printFontSize<<" scalefont setfont (";
        for(unsigned char c:encoding(value,"UTF-8","ISO-8859-1")){
            if(c=='(' || c==')' || c=='\\')job<<'\\'<<char(c);
            else if(c<32 || c>=127)job<<'\\'<<char('0'+(c>>6))<<char('0'+((c>>3)&7))<<char('0'+(c&7));
            else job<<char(c);
        }
        job<<") ";
        if(flags&FONT_UNDERLINE)
            job<<"dup gsave currentpoint 2 sub moveto stringwidth pop 0 rlineto 0.5 setlinewidth stroke grestore ";
        job<<"show\n";
    };
    int page=0;
    for(int row=first;row<=last;++row){
        CLine *line=world->GetOutputLine(row+1);
        const int pageRow=(row-first)%rowsPerPage;
        if(pageRow==0){
            ++page;
            job<<"%%Page: "<<page<<' '<<page<<"\n"<<left<<' '<<top-spacing<<" moveto\n";
            text(world->m_mush_name.str()+" - "+line->m_theTime.Format("%x %X").str(),FONT_BOLD|FONT_UNDERLINE);
        }
        const double y=top-spacing*(3+pageRow);
        job<<left<<' '<<y<<" moveto\n";
        if(line->flags&HORIZ_RULE)job<<612-2*left<<" 0 rlineto 0.5 setlinewidth stroke\n";
        const size_t begin=selection && row==first?selection->first.column:0;
        const size_t end=selection && row==last?selection->second.column:line->len;
        size_t column=0;
        for(POSITION pos=line->styleList.GetHeadPosition();pos;){
            const auto *run=line->styleList.GetNext(pos);
            const size_t start=std::max(begin,column);
            column+=run->iLength;
            const size_t stop=std::min(end,column);
            if(start>=stop)continue;
            const unsigned colour=(run->iFlags&COLOURTYPE)==COLOUR_ANSI && run->iForeColour<8?run->iForeColour:WHITE;
            int flags=(run->iFlags&HILITE)?world->m_nBoldPrintStyle[colour]:world->m_nNormalPrintStyle[colour];
            text(string(line->text+start,stop-start),flags);
        }
        if(row==last || pageRow==rowsPerPage-1){
            job<<left<<' '<<top-spacing*(rowsPerPage+4)<<" moveto\n";
            text("Page "+std::to_string(page),FONT_BOLD);
            job<<"showpage\n";
        }
    }
    job<<"%%EOF\n";
    return job.str();
}
void submitOutputPrint(const string &job,const string &printer){
    std::unique_ptr<FILE,decltype(&fclose)> spool(tmpfile(),fclose);
    if(!spool || fwrite(job.data(),1,job.size(),spool.get())!=job.size() ||
       fflush(spool.get())!=0 || fseek(spool.get(),0,SEEK_SET)!=0)
        ThrowFileException("Cannot create the print spool file.");
    const int input=fileno(spool.get());
    const pid_t child=fork();
    if(child<0)ThrowFileException("Cannot start Solaris lp: %s",strerror(errno));
    if(child==0){
        if(dup2(input,STDIN_FILENO)<0)_exit(127);
        if(input!=STDIN_FILENO)close(input);
        if(printer.empty())execl("/usr/bin/lp","lp","-T","postscript",static_cast<char *>(nullptr));
        else execl("/usr/bin/lp","lp","-T","postscript","-d",printer.c_str(),static_cast<char *>(nullptr));
        _exit(127);
    }
    int status=0;
    pid_t result;
    do {result=waitpid(child,&status,0);}while(result<0 && errno==EINTR);
    if(result!=child || !WIFEXITED(status) || WEXITSTATUS(status)!=0)
        ThrowFileException("Solaris lp did not accept the print job.");
}
void printOutputDialog(){
    if(!world || !total())return;
    const auto epoch=generation;
    Widget dialog=mapDialog(shell,"printOutput","Print World");
    Widget options=XtVaCreateManagedWidget("options",xmRowColumnWidgetClass,dialog,NULL);
    Widget selected=mapToggle(options,"selectionOnly","Print selection only",selectedOutputRange().has_value());
    XtSetSensitive(selected,selectedOutputRange().has_value());
    Widget printer=mapField(options,"printer","Printer (blank for the default)",printDestination);
    Widget file=mapField(options,"postScriptFile","PostScript file (optional)","");
    styleDialog(dialog,"Print World");
    while(dialogAccepted(dialog)){
        if(epoch!=generation || !world)break;
        try{
            const string job=printDocument(XmToggleButtonGetState(selected));
            if(job.empty())break;
            string path=getText(file);
            if(path.empty())submitOutputPrint(job,getText(printer));
            else{
                path=Make_Absolute_Path(path.c_str()).str();
                struct stat previous{};bool exists=false;
                resolveSaveTarget(path,exists,previous);
                if(exists && !confirmQuestion(("Replace "+path+"?").c_str(),true))continue;
                writeArchive(path,job,exists,previous);
            }
            break;
        }catch(CException *error){message(dialog,error->what());error->Delete();}
        catch(const std::exception &error){message(dialog,error.what());}
    }
    XtDestroyWidget(dialog);
}

void printSetupDialog(){
    Widget dialog=mapDialog(shell,"printSetup","Print Setup");
    Widget box=XtVaCreateManagedWidget("setup",xmRowColumnWidgetClass,dialog,NULL);
    Widget printer=mapField(box,"printer","Printer (blank for the default)",printDestination);
    Widget size=mapField(box,"fontSize","Courier font size (points)",std::to_string(printFontSize));
    Widget left=mapField(box,"leftMargin","Left margin (mm)",std::to_string(printLeftMargin));
    Widget top=mapField(box,"topMargin","Top margin (mm)",std::to_string(printTopMargin));
    Widget lines=mapField(box,"linesPerPage","Lines per page",std::to_string(printLinesPerPage));
    styleDialog(dialog,"Print Setup");
    auto number=[](Widget field,int minimum,int maximum,int &value){
        const string input=getText(field);
        char *end=nullptr;
        const long n=strtol(input.c_str(),&end,10);
        if(end==input.c_str() || *end || n<minimum || n>maximum)return false;
        value=n;
        return true;
    };
    while(dialogAccepted(dialog)){
        int sizeValue,leftValue,topValue,lineCount;
        if(!number(size,6,36,sizeValue) || !number(left,0,100,leftValue) ||
           !number(top,0,100,topValue) || !number(lines,5,120,lineCount) ||
           lineCount*sizeValue>792-topValue*72.0/25.4){
            message(dialog,"Enter page settings that fit on Letter paper.");
            continue;
        }
        const string destination=getText(printer);
        if(!savePreferences({{"SolarisPrinter",destination},{"PrinterFontSize",std::to_string(sizeValue)},
            {"PrinterLeftMargin",std::to_string(leftValue)},{"PrinterTopMargin",std::to_string(topValue)},
            {"PrinterLinesPerPage",std::to_string(lineCount)}}))continue;
        printDestination=destination;printFontSize=sizeValue;printLeftMargin=leftValue;
        printTopMargin=topValue;printLinesPerPage=lineCount;
        break;
    }
    XtDestroyWidget(dialog);
}

void printingSettings(){
    if(!world)return;
    Widget dialog=mapDialog(shell,"printingSettings","World Printing");
    Widget box=XtVaCreateManagedWidget("styles",xmRowColumnWidgetClass,dialog,NULL);
    constexpr const char *colours[]={"Black","Red","Green","Yellow","Blue","Magenta","Cyan","White"};
    constexpr const char *labels[]={"Bold","Italic","Underline"};
    constexpr int bits[]={FONT_BOLD,FONT_ITALIC,FONT_UNDERLINE};
    Widget toggles[8][2][3]{};
    auto heading=[](Widget parent,const char *text,int width){
        Widget labelWidget=XtVaCreateManagedWidget("heading",xmLabelWidgetClass,parent,
            XmNwidth,width,XmNrecomputeSize,False,XmNalignment,XmALIGNMENT_BEGINNING,NULL);
        setLabel(labelWidget,text);
    };
    Widget headers=XtVaCreateManagedWidget("columns",xmRowColumnWidgetClass,box,XmNorientation,XmHORIZONTAL,NULL);
    heading(headers,"ANSI colour",86);
    heading(headers,"Normal intensity",240);
    heading(headers,"Bold intensity",240);
    for(size_t colour=0;colour<8;++colour){
        Widget row=XtVaCreateManagedWidget("colour",xmRowColumnWidgetClass,box,XmNorientation,XmHORIZONTAL,NULL);
        heading(row,colours[colour],86);
        for(size_t intensity=0;intensity<2;++intensity){
            Widget styles=XtVaCreateManagedWidget("intensity",xmRowColumnWidgetClass,row,XmNorientation,XmHORIZONTAL,NULL);
            const int flags=intensity?world->m_nBoldPrintStyle[colour]:world->m_nNormalPrintStyle[colour];
            for(size_t style=0;style<3;++style){
                const auto name="printStyle"+std::to_string(colour)+"_"+std::to_string(intensity)+"_"+std::to_string(style);
                toggles[colour][intensity][style]=mapToggle(styles,name.c_str(),labels[style],(flags&bits[style])!=0);
            }
        }
    }
    styleDialog(dialog,"World Printing");
    const auto *document=world.get();
    const bool accepted=dialogAccepted(dialog);
    if(accepted && world.get()==document){
        bool changed=false;
        for(size_t colour=0;colour<8;++colour){
            for(size_t intensity=0;intensity<2;++intensity){
                auto &flags=intensity?world->m_nBoldPrintStyle[colour]:world->m_nNormalPrintStyle[colour];
                int value=0;
                for(size_t style=0;style<3;++style)
                    if(XmToggleButtonGetState(toggles[colour][intensity][style]))value|=bits[style];
                changed|=flags!=value;
                flags=value;
            }
        }
        if(changed)world->SetModifiedFlag();
    }
    XtDestroyWidget(dialog);
}
