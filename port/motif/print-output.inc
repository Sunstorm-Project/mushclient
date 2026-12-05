// Build a native PostScript job from the retained output and ANSI print styles.
string printDocument(bool selected){
    const auto selection=selected?selectedOutputRange():std::nullopt;
    const long count=world->GetLinesInBufferCount();
    if(!count || (selected && !selection))return {};
    const int first=selection?selection->first.row:0;
    const int last=selection?selection->second.row:int(count)-1;
    constexpr int rowsPerPage=56;
    std::ostringstream job;
    job<<"%!PS-Adobe-3.0\n%%Pages: "<<(last-first+rowsPerPage)/rowsPerPage
       <<"\n%%BoundingBox: 0 0 612 792\n%%EndComments\n"
       <<"/F {/base exch def /name exch def base findfont dup length dict begin "
         "{1 index /FID ne {def} {pop pop} ifelse} forall "
         "/Encoding ISOLatin1Encoding def currentdict end name exch definefont pop} bind def\n"
       <<"/MC /Courier F /MCB /Courier-Bold F /MCI /Courier-Oblique F /MCBI /Courier-BoldOblique F\n";
    auto text=[&](const string &value,int flags){
        const char *font=(flags&FONT_BOLD)?((flags&FONT_ITALIC)?"MCBI":"MCB"):((flags&FONT_ITALIC)?"MCI":"MC");
        job<<'/'<<font<<" findfont 10 scalefont setfont (";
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
            job<<"%%Page: "<<page<<' '<<page<<"\n36 756 moveto\n";
            text(world->m_mush_name.str()+" - "+line->m_theTime.Format("%x %X").str(),FONT_BOLD|FONT_UNDERLINE);
        }
        const int y=732-12*pageRow;
        job<<"36 "<<y<<" moveto\n";
        if(line->flags&HORIZ_RULE)job<<"540 0 rlineto 0.5 setlinewidth stroke\n";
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
            job<<"36 42 moveto\n";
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
    Widget printer=mapField(options,"printer","Printer (blank for the default)","");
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
