// Original input/history methods with native edit-control storage.
#pragma once
static void testInputApi(){
    {CommandEditor edit;edit.SetWindowText("abcdef");edit.SetSel(5,1);
     require(edit.first==1&&edit.last==5&&edit.caret==1,"reverse selection retains insertion end");
     edit.SetSel(-1,0);require(edit.first==1&&edit.last==1,"selection removal preserves caret");}
    {WorldOptions completion;auto &input=completion.commandView;
     completion.m_strTabCompletionDefaults="Amber Amulet";
     completion.m_bLowerCaseTabCompletion=false;completion.m_bTabCompletionSpace=false;
     input.SetCommand("am");input.OnKeysTab();require(completion.GetCommand()=="Amber","completion uses first original default prefix match");
     completion.m_bLowerCaseTabCompletion=true;completion.m_bTabCompletionSpace=true;
     input.SetCommand("AM");input.OnKeysTab();require(completion.GetCommand()=="amber ","completion case and trailing-space preferences");
     completion.m_bLowerCaseTabCompletion=false;completion.m_bTabCompletionSpace=false;
     input.SetCommand("amXYZ");input.editor.SetSel(2,2);input.OnKeysTab();
     require(completion.GetCommand()=="Amber XYZ"&&!completion.m_bTabCompletionSpace,"mid-word completion adds separator and restores option");
     input.SetCommand("look (am");input.OnKeysTab();require(completion.GetCommand()=="look (Amber","original global word delimiter");
     input.SetCommand("am");input.editor.SetSel(0,2);input.OnKeysTab();require(completion.GetCommand()=="am","selection prevents completion");
     input.SetCommand("Amber");input.OnKeysTab();require(completion.GetCommand()=="Amber","exact word is not a completion");
     auto old=std::make_unique<CLine>(0,32,0,WHITE,BLACK,false);
     auto recent=std::make_unique<CLine>(1,32,0,WHITE,BLACK,false);
     std::memcpy(old->text,"Amethyst",8);old->len=8;
     std::memcpy(recent->text,"Obsidian",8);recent->len=8;
     completion.m_LineList.AddTail(old.get());completion.m_LineList.AddTail(recent.get());
     completion.m_strTabCompletionDefaults="";completion.m_iTabCompletionLines=1;
     input.SetCommand("am");input.OnKeysTab();require(completion.GetCommand()=="am","completion respects recent-line limit");
     completion.m_iTabCompletionLines=2;input.OnKeysTab();require(completion.GetCommand()=="Amethyst","completion searches older output within limit");
     input.SetCommand("ob");input.OnKeysTab();require(completion.GetCommand()=="Obsidian","completion searches recent output first");
     completion.m_strTabCompletionDefaults="Obelisk";input.SetCommand("ob");input.OnKeysTab();
     require(completion.GetCommand()=="Obelisk","defaults precede output matches");
     input.AddToCommandHistory("get silver sword  ");input.SetCommand("hold ");completion.m_bCtrlBackspaceDeletesLastWord=false;
     input.OnRepeatLastWord();require(completion.GetCommand()=="hold sword","original last-word recall ignores trailing spaces");
     completion.m_bCtrlBackspaceDeletesLastWord=true;input.SetCommand("cast red dragon now");input.editor.SetSel(15,15);input.OnRepeatLastWord();
     require(completion.GetCommand()=="cast red now"&&input.editor.caret==8,"word deletion retains text after cursor and restores caret");
     input.editor.SetSel(5,8);input.OnRepeatLastWord();require(completion.GetCommand()=="cast  now","word deletion removes selection");
     completion.m_LineList.RemoveAll();
    }
    std::string error,wire;WorldOptions doc;BindLuaCallbacks(doc);
    doc.onScriptError=[&](const CString &text){error=text.str();};
    doc.onPacket=[&](const std::string &text){wire+=text;};
    doc.m_nativeScriptOwner.reset(new CScriptEngine(doc));doc.m_ScriptEngine=doc.m_nativeScriptOwner.get();
    require(!doc.m_ScriptEngine->CreateScriptEngine(),"input API engine");
    auto run=[&](const char *code){if(doc.m_ScriptEngine->Parse(code,"Original input API regression"))
        throw std::runtime_error("Input API: "+error);};
    run(R"lua(
assert(GetCommand()=='' and GetCommandList(0)==nil)
assert(SetCommand('look north')==0 and SetCommand('wrong')==error_code.eCommandNotEmpty)
assert(SetCommandSelection(1,4)==0 and PasteCommand('go')=='look' and GetCommand()=='go north')
SelectCommand(); assert(PasteCommand('')=='go north' and GetCommand()=='')
assert(SetCommand('cast torch')==0 and PushCommand()=='cast torch' and GetCommand()=='')
assert(GetCommandList(1)[1]=='cast torch')
assert(SetCommand('cast lamp')==0 and PushCommand()=='cast lamp')
local list=GetCommandList(-1);assert(#list==2 and list[1]=='cast lamp' and list[2]=='cast torch')
DeleteCommandHistory(); assert(GetCommandList(0)==nil)
)lua");
    auto &view=doc.commandView;
    doc.m_iConnectPhase=eConnectConnectedToMud;doc.m_pSocket=&doc;doc.m_display_my_input=false;
    doc.m_bArrowKeysWrap=false;doc.m_bArrowRecallsPartial=false;doc.m_bAltArrowRecallsPartial=false;
    doc.m_bConfirmBeforeReplacingTyping=false;doc.m_bSaveDeletedCommand=false;doc.m_bAutoRepeat=false;
    view.SendCommand("one",FALSE);view.SendCommand("two",FALSE);view.SendCommand("three",FALSE);
    view.SendCommand("three",FALSE);
    require(wire=="one\r\ntwo\r\nthree\r\nthree\r\n"&&view.m_inputcount==3,"typed send and duplicate history filtering");wire.clear();
    view.OnKeysPrevcommand();require(doc.GetCommand()=="three","previous history begins at tail");
    view.OnKeysPrevcommand();require(doc.GetCommand()=="two","previous history traversal");
    view.OnKeysNextcommand();require(doc.GetCommand()=="three","next history traversal");
    view.OnKeysNextcommand();require(doc.GetCommand().IsEmpty(),"history bottom clears input");
    doc.m_bNoEcho=true;view.SendCommand("hidden",FALSE);
    require(view.m_inputcount==3,"server no-echo suppresses typed history");
    doc.m_bAlwaysRecordCommandHistory=true;view.SendCommand("recorded",FALSE);
    require(view.m_last_command=="recorded","always-record history preference");
    doc.m_bNoEcho=false;doc.m_bAlwaysRecordCommandHistory=false;
    doc.DeleteCommandHistory();doc.m_nHistoryLines=3;
    for(const char *text:{"one","two","three","four"})view.AddToCommandHistory(text);
    run("local h=GetCommandList(0);assert(#h==3 and h[1]=='four' and h[3]=='two')");
    doc.DeleteCommandHistory();
    for(const char *text:{"take torch","go north","take lamp"})view.AddToCommandHistory(text);
    view.editor.SetWindowText("take");view.OnChange();doc.m_bAltArrowRecallsPartial=true;
    view.OnAltUparrow();require(doc.GetCommand()=="take lamp","partial history recalls last prefix match");
    view.OnAltUparrow();require(doc.GetCommand()=="take torch","partial history skips nonmatches");
    view.OnAltDownarrow();require(doc.GetCommand()=="take lamp","partial history forward traversal");
    doc.m_bAltArrowRecallsPartial=false;view.AddToCommandHistory("last");
    view.editor.SetWindowText("draft");view.OnChange();doc.m_bConfirmBeforeReplacingTyping=true;
    view.onConfirm=[](const CString &){return false;};view.OnKeysPrevcommand();
    require(doc.GetCommand()=="draft","cancel history replacement retains typed text");
    view.onConfirm=[](const CString &){return true;};doc.m_bSaveDeletedCommand=true;view.OnKeysPrevcommand();
    require(doc.GetCommand()=="last"&&view.m_last_command=="draft","confirmed replacement preserves discarded typing");
    doc.m_bConfirmBeforeReplacingTyping=false;doc.m_bSaveDeletedCommand=false;
    doc.DeleteCommandHistory();wire.clear();
    doc.m_bEnableAutoSay=true;doc.m_strAutoSayString="say ";doc.m_strOverridePrefix="!";doc.m_bExcludeMacros=false;
    view.SendCommand("hello",FALSE);view.SendCommand("!north",FALSE);
    require(wire=="say hello\r\nnorth\r\n"&&view.m_last_command=="!north","original auto-say and override history");
    doc.m_bEnableAutoSay=false;doc.m_bAutoRepeat=true;view.SendCommand("again",FALSE);
    int first,last;view.editor.GetSel(first,last);
    require(doc.GetCommand()=="again"&&first==0&&last==5&&!view.m_bChanged,"auto-repeat restores and selects original command");
    doc.m_bAutoRepeat=false;doc.DeleteCommandHistory();wire.clear();
    run("assert(SendPush('pushed')==0 and GetCommandList(1)[1]=='pushed'); assert(SendSpecial('special',false,false,false,false)==0 and #GetCommandList(0)==1)");
    require(wire=="pushed\r\nspecial\r\n","original history-aware sender APIs");
    run("assert(AddAlias('omit','omit','',alias_flag.Enabled)==0 and SetAliasOption('omit','omit_from_command_history','y')==0)");
    view.SendCommand("omit",FALSE);require(view.m_last_command=="pushed","alias history omission preserved");
    wire.clear();doc.DeleteCommandHistory();
    doc.m_bEnableAutoSay=true;doc.m_bDoNotAddMacrosToCommandHistory=false;
    doc.m_macros[MAC_F2]="macro north";doc.m_macro_type[MAC_F2]=SEND_NOW;
    view.OnMacroCommand(inputids::ID_MACRO_F2);
    require(wire=="macro north\r\n"&&doc.m_bEnableAutoSay&&view.m_last_command=="macro north","macro sends without auto-say and restores preference");
    doc.m_bDoNotAddMacrosToCommandHistory=true;doc.m_macros[MAC_F2]="unrecorded";
    view.SendMacro(MAC_F2);require(view.m_last_command=="macro north","macro history exclusion");
    doc.m_macro_type[MAC_F2]=REPLACE_COMMAND;view.editor.SetWindowText("draft");
    view.SendMacro(MAC_F2);require(doc.GetCommand()=="unrecorded","macro replaces command");
    doc.m_macro_type[MAC_F2]=ADD_TO_COMMAND;view.editor.SetSel(0,10);view.m_bChanged=false;view.SendMacro(MAC_F2);
    require(doc.GetCommand()=="unrecorded"&&view.m_bChanged,"macro inserts at selection and notifies command change");
    doc.m_keypad_enable=true;doc.m_keypad[eKeypad_8]="north";
    doc.m_keypad[eCtrl_Keypad_8]="up";wire.clear();
    view.OnKeypadCommand(inputids::ID_KEYPAD_8);view.OnKeypadCommand(inputids::ID_CTRL_KEYPAD_8);
    require(wire=="north\r\nup\r\n"&&view.m_last_command=="macro north"&&doc.m_bEnableAutoSay,"normal/control keypad sends without history or auto-say");
    doc.m_keypad_enable=false;view.editor.SetWindowText("");
    view.OnKeypadCommand(inputids::ID_KEYPAD_8);view.OnKeypadCommand(inputids::ID_CTRL_KEYPAD_PLUS);
    require(doc.GetCommand()=="8+","disabled keypad inserts literal keys");
    doc.m_bEnableAutoSay=false;
    doc.m_iConnectPhase=eConnectNotConnected;
    run("assert(SendPush('closed')==error_code.eWorldClosed)");
    doc.commandView.editor.SetWindowText("");doc.PortCommandBuffer("first");doc.PortCommandBuffer("second");
    require(doc.GetCommand()=="first","send-to-command uses original empty-buffer rule");
}
