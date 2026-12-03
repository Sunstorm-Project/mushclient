#include <wx/wx.h>
#include <wx/menu.h>
#include "native_theme.h"
#if defined(__WXMOTIF__)
#include <Xm/Xm.h>
namespace {
struct InterfaceFonts {XmFontList explicitFont=nullptr,systemFont=nullptr;};
XmFontList SystemFont(Widget widget) {
    // CDE publishes these through X resources. The interface alias is the CDE
    // default when the session has no explicit preference, as on stock Solaris.
    XtResource resources[]={
        {const_cast<char*>("fontList"),const_cast<char*>("FontList"),const_cast<char*>(XmRFontList),sizeof(XmFontList),XtOffsetOf(InterfaceFonts,explicitFont),const_cast<char*>(XtRImmediate),nullptr},
        {const_cast<char*>("systemFontList"),const_cast<char*>("SystemFontList"),const_cast<char*>(XmRFontList),sizeof(XmFontList),XtOffsetOf(InterfaceFonts,systemFont),const_cast<char*>(XtRString),const_cast<char*>("-dt-interface system-medium-r-normal-s*-*-*-*-*-*-*-*-*:")}
    };
    InterfaceFonts fonts;
    XtGetApplicationResources(widget,&fonts,resources,XtNumber(resources),nullptr,0);
    return fonts.explicitFont?fonts.explicitFont:fonts.systemFont;
}
void Apply(Widget widget) {
    if(!widget)return;
    if(XmFontList font=SystemFont(widget))XtVaSetValues(widget,XmNfontList,font,nullptr);
}
void Apply(wxMenu *menu) {
    Apply(static_cast<Widget>(menu->GetButtonWidget()));
    for(auto node=menu->GetMenuItems().GetFirst();node;node=node->GetNext()) {
        wxMenuItem *item=node->GetData();
        if(!item->IsSeparator())Apply(static_cast<Widget>(item->GetButtonWidget()));
        if(item->GetSubMenu())Apply(item->GetSubMenu());
    }
}
}
#endif
void ApplySystemMenuFonts(wxMenuBar *bar) {
#if defined(__WXMOTIF__)
    for(unsigned i=0;i<bar->GetMenuCount();++i)Apply(bar->GetMenu(i));
#else
    (void)bar;
#endif
}
