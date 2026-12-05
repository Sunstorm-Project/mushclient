// Native edit-control boundary for original CSendView command behavior.
#pragma once
#include "input_command_ids.h"
struct CommandEditor {
    CString text;int first=0,last=0,caret=0;
    // CEdit replacement delivers EN_CHANGE even for programmatic insertion.
    std::function<void()> onReplace;
    std::function<void(CommandEditor &)> onRead;
    std::function<void(const CommandEditor &)> onWrite;
    void Read(){if(onRead)onRead(*this);}
    void Write(){if(onWrite)onWrite(*this);}
    void GetWindowText(CString &value){Read();value=text;}
    void GetSel(int &a,int &b){Read();a=first;b=last;}
    void SetWindowText(LPCTSTR value){
        undo.reset();
        pendingUndo.reset();
        text=value;first=last=caret=0;Write();
    }
    void SetSel(int a,int b,BOOL=TRUE){Read();int length=text.GetLength();
        if(a<0){first=last=caret;Write();return;}
        a=std::min(a,length);b=b<0?length:std::min(b,length);
        first=std::min(a,b);last=std::max(a,b);caret=b;Write();}
    void ReplaceSel(LPCTSTR value,BOOL canUndo=TRUE){
        Read();
        Replace(first,last,value,canUndo);
    }
    bool ReplaceRange(int start,int end,LPCTSTR value,const CString &expected){
        Read();
        if(text!=expected)return false;
        Replace(start,end,value,TRUE);
        return true;
    }

private:
    void Replace(int start,int end,LPCTSTR value,BOOL canUndo){
        CString insert=value;
        CString replacement=text.Left(start)+insert+text.Mid(end);
        if(replacement!=text){
            if(canUndo)undo=Snapshot();
            else undo.reset();
        }
        text=replacement;first=last=caret=start+insert.GetLength();
        Write();if(onReplace)onReplace();
    }

public:
    void BeginNativeEdit(){
        Read();
        pendingUndo=Snapshot();
    }

    void CommitNativeEdit(){
        if(!pendingUndo)return;
        Read();
        if(text!=pendingUndo->text)undo=std::move(pendingUndo);
        pendingUndo.reset();
    }

    bool CanUndo() const{return undo.has_value();}

    void Undo(){
        if(!undo)return;
        Read();
        EditState previous=std::move(*undo);
        undo=Snapshot();
        pendingUndo.reset();
        text=std::move(previous.text);
        first=previous.first;
        last=previous.last;
        caret=previous.caret;
        Write();
        if(onReplace)onReplace();
    }

private:
    struct EditState{CString text;int first,last,caret;};
    EditState Snapshot() const{return {text,first,last,caret};}
    std::optional<EditState> undo,pendingUndo;
};
inline CString GetText(CommandEditor &editor){CString text;editor.GetWindowText(text);return text;}
class NativeCommandView {
    WorldOptions *document;
public:
    #include "command_status.h"
    explicit NativeCommandView(WorldOptions *doc):document(doc){editor.onReplace=[this]{OnChange();};}
    WorldOptions *GetDocument(){return document;}
    CommandEditor editor;
    CommandEditor &GetEditCtrl(){return editor;}
    int GetWindowTextLength(){return GetText(editor).GetLength();}
    CStringList m_msgList;
    CString m_last_command,m_strPartialCommand;
    long m_inputcount=0;POSITION m_HistoryPosition=nullptr;
    int m_iHistoryStatus=eAtBottom;bool m_bChanged=false;
    struct {POSITION m_pFindPosition=nullptr;long m_nCurrentLine=0;BOOL m_bAgain=FALSE;} m_HistoryFindInfo;
    std::function<bool(const CString &)> onConfirm;
    std::function<void()> onLayout,onWrap,onUnpause;
    bool ConfirmReplace(const CString &text){return onConfirm&&onConfirm(text);}
    void OnChange(){m_bChanged=true;if(onLayout)onLayout();NotifyPluginCommandChanged();if(onWrap)onWrap();}
    std::function<CLineList *()> onCompletionLines;
    CLineList &CompletionLines();
    // Xt batches selection updates until the event handler returns.
    void LockWindowUpdate(){}
    void UnlockWindowUpdate(){}
    bool TabCompleteOneLine(WorldOptions *,int,int,const CString &,const CString &);
    void OnKeysTab();
    CString changeFrom,changeTo;
    bool GlobalChange(CString,CString);
    void OnRepeatLastWord();
    void OnRepeatLastCommand();
    void SendMacro(int);
    void OnAcceleratorCommand(UINT);
    BOOL OnMacroCommand(UINT);
    BOOL OnKeypadCommand(UINT);
    void NotifyPluginCommandChanged();
    void AddToCommandHistory(const CString &);
    void SetCommand(LPCTSTR);
    void SendCommand(const CString,BOOL,BOOL=TRUE);
    bool CheckTyping(WorldOptions *,CString);
    void OnKeysNextcommand();void OnKeysPrevcommand();
    void OnAltDownarrow();void OnAltUparrow();
};
