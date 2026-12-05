#pragma once
#include "../mfc_shim.h"
#include <algorithm>
#include <cstdint>

namespace mushworld {
class NativeProgressDialog {
public:
    virtual ~NativeProgressDialog()=default;

    void SetStatus(LPCTSTR text){status=text;Refresh();}
    void SetRange(int first,int last){
        lower=first;
        upper=std::max(first,last);
        position=std::clamp(position,lower,upper);
        Refresh();
    }
    void SetPos(int value){
        PumpMessages();
        position=std::clamp<std::int64_t>(value,lower,upper);
        Refresh();
    }
    void SetStep(int value){step=value;}
    void StepIt(){
        PumpMessages();
        const auto next=position+step;
        const auto span=upper-lower;
        position=span>0 && next>upper
            ? lower+(next-lower)%span
            : std::clamp(next,lower,upper);
        Refresh();
    }
    BOOL CheckCancelButton(){
        PumpMessages();
        const bool result=cancelled;
        cancelled=false;
        return result;
    }

protected:
    CString status;
    bool cancelled=false;
    int Percent() const {
        const auto span=upper-lower;
        return span?int((position-lower)*100/span):0;
    }
    virtual void Refresh(){}
    virtual void PumpMessages(){}

private:
    std::int64_t lower=0,upper=100,position=0,step=10;
};
}
