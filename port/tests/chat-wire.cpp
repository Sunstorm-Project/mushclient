#include "../core/chat_wire.h"
#include <cstdio>
#include <cstdlib>
#include <string>

using namespace mushchat;

static void check(bool condition,const char *message){
    if(condition)return;
    std::fprintf(stderr,"FAIL: %s\n",message);
    std::exit(1);
}

static void splitFrame(Wire &wire,const std::string &bytes,unsigned command,const CString &payload){
    for(size_t index=0;index<bytes.size()-1;++index){
        wire.append(bytes.data()+index,1);
        check(!wire.next(),"incomplete frame must wait for more bytes");
    }
    wire.append(bytes.data()+bytes.size()-1,1);
    auto frame=wire.next();
    check(frame && frame->command==command && frame->text==payload,"exact frame decoded");
    check(!wire.next(),"received frame consumed exactly once");
}

int main(){
    Wire mud(eChatMudMaster);
    const std::string mudText="\x05" "hello" "\xff";
    check(mud.encode(CHAT_TEXT_PERSONAL,"hello").str()==mudText,"original MudMaster text bytes");
    check(mud.encode(CHAT_TEXT_PERSONAL,CString("a\xff" "b",3)).str()=="\x05" "ayb" "\xff",
          "MudMaster reserves FF as delimiter");
    splitFrame(mud,mudText,CHAT_TEXT_PERSONAL,"hello");

    std::string binary(500,'\0');
    binary[10]=char(0xff);
    const CString block(binary);
    const std::string blockBytes="\x17"+binary+"\xff";
    check(mud.encode(CHAT_FILE_BLOCK,block).str()==blockBytes,"MudMaster file bytes are unescaped");
    splitFrame(mud,blockBytes,CHAT_FILE_BLOCK,block);
    const std::string combined=mudText+blockBytes+mudText;
    mud.append(combined.data(),combined.size());
    check(mud.next()->command==CHAT_TEXT_PERSONAL && mud.next()->command==CHAT_FILE_BLOCK &&
          mud.next()->command==CHAT_TEXT_PERSONAL && !mud.next(),"multiple frames in one receive");

    Wire zchat(eChatZMud,0xfedcba98U);
    const std::string stamped("\x05\0\x07\0\x98\xba\xdc\xfe" "mud",11);
    check(zchat.encode(CHAT_TEXT_PERSONAL,"mud").str()==stamped,"zChat fields and stamp are little-endian");
    splitFrame(zchat,stamped,CHAT_TEXT_PERSONAL,CString(stamped.data()+4,7));
    CString message(stamped.data()+4,7);
    check(zchat.GetStamp(message)==0xfedcba98U && message=="mud","zChat stamp decoded without consuming text");
    check(zchat.encode(CHAT_VERSION,"").str()==std::string("\x13\0\0\0",4),"empty zChat frame");
    bool rejected=false;
    try{zchat.encode(CHAT_TEXT_EVERYBODY,CString(std::string(65532,'x')));}
    catch(const std::length_error &){rejected=true;}
    check(rejected,"oversized zChat text rejected before length truncation");
    mud.append("\xff",1);
    rejected=false;
    try{mud.next();}
    catch(const std::invalid_argument &){rejected=true;}
    check(rejected,"empty MudMaster command rejected");
    std::puts("Original MudMaster and zChat wire framing passed");
}
