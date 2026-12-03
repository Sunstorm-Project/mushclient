"""Select the original document dispatch and view layout for native miniwindows."""
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parents[2]
out = Path(sys.argv[1])
names = ('WindowCreate WindowDelete WindowShow WindowPosition WindowResize WindowList '
         'WindowSetPixel WindowGetPixel WindowSetZOrder WindowRectOp WindowLine '
         'WindowAddHotspot WindowDeleteHotspot WindowDeleteAllHotspots WindowHotspotList WindowHotspotInfo '
         'WindowMoveHotspot WindowHotspotTooltip WindowDragHandler WindowScrollwheelHandler '
         'WindowTransformImage WindowCreateImage WindowImageOp WindowCircleOp WindowArc WindowBezier WindowPolygon WindowMenu '
         'WindowBlendImage WindowMergeImageAlpha WindowFilter WindowGradient '
         'WindowLoadImage WindowLoadImageMemory WindowDrawImageAlpha WindowGetImageAlpha '
         'WindowDrawImage WindowImageFromWindow WindowImageList WindowImageInfo '
         'WindowWrite WindowInfo WindowFontList WindowFontInfo WindowFont WindowText WindowTextWidth').split()
doc = (root/'doc.h').read_text()
declarations = []
source = (root/'scripting/methods/methods_miniwindows.cpp').read_text()
parts = []
for name in names:
    prefix = r'^  ' if name=='WindowLoadImageMemory' else r'afx_msg '
    declaration, = re.findall(prefix+r'(\w+ '+name+r'\([^;]*\);)',doc,re.M)
    declarations.append(declaration.replace('VARIANT','NativeStringVariant').replace('BSTR','CString'))
    start = re.search(r'^\w+ CMUSHclientDoc::'+name+r'\(',source,re.M).start()
    # Upstream closing braces are indented differently across these methods.
    end = re.search(r'\n(?:\}|  \}\s*//[^\n]*end of CMUSHclientDoc::'+name+r'\b)', source[start:]).end()
    body = source[start:start+end]
    if name == 'WindowMenu':
        # The Solaris document has one native output pane.
        body=body[:body.index('CView* pView')] + body[body.index('if (pView && it'):].replace('pView && ','').replace(', (CMUSHView *) pView','')
        body=body.replace('BSTR ', 'CString ').replace('strResult.AllocSysString()', 'strResult')
    if name == 'WindowAddHotspot':
        a=body.index('  // in mouse was over hotspot')
        b=body.index('  bInWindowAddHotspot = false;',a)
        body=body[:a]+'  if(status==eOK && onHotspotAdded) onHotspotAdded(*mw,HotspotId);\n'+body[b:]
    if name == 'WindowCreate':
        # Allocate the bitmap before publishing a new window or replacing its contents.
        body = body.replace('CMiniWindow * pMiniWindow = NULL;',
                            'CMiniWindow * pMiniWindow = NULL;\n  std::unique_ptr<CMiniWindow> created;')
        body = body.replace('pMiniWindow = new CMiniWindow ();\n    m_MiniWindows [Name] = pMiniWindow;',
                            'created.reset(new CMiniWindow);\n    pMiniWindow = created.get();')
        body = body.replace('pMiniWindow->Create (', 'pMiniWindow->drawing = miniDrawing;\n  pMiniWindow->Create (')
        body = body.replace('  SortWindows ();','  if(created){m_MiniWindows.emplace(Name,pMiniWindow);created.release();}\n  SortWindows ();')
        body = body.replace('Width < 0 || Height < 0','!CMiniWindowSizeFits(Width, Height)')
    if name == 'WindowResize':
        body = body.replace('Width < 0 || Height < 0','!CMiniWindowSizeFits(Width, Height)')
    if name in ('WindowCreate','WindowResize'):
        body = body.replace('{', 'try {', 1) + ' catch(const std::bad_alloc &){return eBadParameter;}'
    parts.append(body.replace('UpdateAllViews (NULL);','Repaint();'))
(out/'miniwindow_methods.h').write_text('\n'.join(declarations)+'\n')

def section(file, start, end):
    text=(root/file).read_text()
    assert text.count(start)==1
    return text[text.index(start):text.index(end,text.index(start))]
parts += [section('doc.cpp','bool lessWindow (','void CMUSHclientDoc::FixInputWrap'),
          section('miniwindow.cpp','long CMiniWindow::Position(', '/*'),
          section('miniwindow.cpp','void  CMiniWindow::Show (','/*'),
          section('miniwindow.cpp','long CMiniWindow::SetZOrder(', 'long CMiniWindow::GetPixel')]
# Preserve the upstream visibility, coordinate and alignment rules.
menu=section('miniwindow.cpp','CString CMiniWindow::Menu(', 'CPoint menupoint')
menu=menu.replace(', CMUSHView* pView','').replace('int align =','enum {TPM_LEFTALIGN=0,TPM_TOPALIGN=0,TPM_CENTERALIGN=1,TPM_RIGHTALIGN=2,TPM_VCENTERALIGN=4,TPM_BOTTOMALIGN=8};\nint align =')
menu=menu.replace('StringToVector (p, v, "|")','mushworld::StringToVector(p,v,"|",true)')
limit=re.search(r'^#define MXP_MENU_COUNT (\d+)',(root/'mushview.h').read_text(),re.M)[1]
parts.append(menu+'  return trackMiniMenu(drawing, Left, Top, align, v, bReturnNumber, '+limit+');\n}')
# Keep the original point-count rules, coordinate parser and error ordering.
for method, endpoint in [('Bezier', '  pdc->SetBkMode'), ('Polygon', '  // create requested pen')]:
    body=section('miniwindow.cpp','long CMiniWindow::'+method+'(',endpoint)
    if method=='Polygon':
        a=body.index('  CBrush br;')
        b=body.index('  vector<string> v;',a)
        body=body[:a]+'  if(BrushStyle<0 || BrushStyle>12) return eBrushStyleNotValid;\n'+body[b:]
    body=body.replace('vector<POINT>', 'vector<MiniPoint>').replace('IsStringNumber (','mushregexp::IsStringNumber (')
    body=body.replace('StringToVector (Points, v, ",")','mushworld::StringToVector (Points, v, ",", true)')
    if method=='Bezier':
        body+='  if(drawing) drawMiniBezier(*this,points,PenColour,PenStyle,PenWidth);\n'
    else:
        body+='  drawMiniPolygon(*this,points,PenColour,PenStyle,PenWidth,BrushColour,BrushStyle,Close,Winding);\n'
    parts.append(body+'  return eOK;\n}')
parts.append(section('miniwindow.cpp','long CMiniWindow::Write (','  // get window data') +
             '  return WriteMiniBitmap(*this,FileName,strFileName.Right(4).CompareNoCase(".png")==0);\n}')
helpers=section('miniwindow.cpp','static void SetUpVariantLong (','// return info about the select font')
parts.append(helpers.replace('strContents.AllocSysString ()','strContents').replace('const COleDateTime iContents','const std::time_t iContents'))
info=section('miniwindow.cpp','void CMiniWindow::Info (','// loads an image file')
parts.append(info.replace('COleDateTime (m_tDateInstalled.GetTime ())','installed'))
parts.append(section('miniwindow.cpp','void CMiniWindow::FontList (','//helper function').replace('FontMapIterator','auto').replace('m_Fonts','fonts'))
font_info=section('miniwindow.cpp','void CMiniWindow::FontInfo (','// return list of fonts')
a=font_info.index('  CFont* oldFont')
b=font_info.index('  switch (InfoType)',a)
font_info=font_info[:a]+'  const auto &tm=it->second->metrics;\n  const CString &rString=it->second->face;\n'+font_info[b:]
parts.append(font_info.replace('FontMapIterator','auto').replace('m_Fonts','fonts').replace('  pdc->SelectObject(oldFont);',''))
parts.append(section('miniwindow.cpp','void CMiniWindow::ImageList(','// return info about the selected image').replace('ImageMapIterator','auto'))
image_info=section('miniwindow.cpp','void CMiniWindow::ImageInfo (','}  // end of CMiniWindow::ImageInfo')+'}'
a=image_info.index('  CBitmap * bitmap')
b=image_info.index('  switch (InfoType)',a)
parts.append((image_info[:a]+'  const auto &bi=it->second;\n'+image_info[b:]).replace('ImageMapIterator','auto'))
hotspots=section('miniwindow.h','class CHotspot','\n// flags\n').replace('CRect','MiniRect')
(out/'miniwindow_hotspot_types.h').write_text(hotspots)
for name in ('AddHotspot','DeleteHotspot','DeleteAllHotspots','HotspotList','HotspotInfo','MoveHotspot',
             'HotspotTooltip','DragHandler','ScrollwheelHandler'):
    method=re.search(r'^(?:void|long) CMiniWindow::'+name+r'\(.*?\n  \}[^\n]*end of CMiniWindow::'+name+r'\b',
                     (root/'miniwindow.cpp').read_text(),re.M|re.S).group()
    parts.append(method.replace('CRect','MiniRect'))
world_call=section('doc.cpp','void CMUSHclientDoc::ExecuteHotspotScript (','  // prepare for the arguments:')
parts.append(world_call+'}')
send=section('mushview.cpp','void CMUSHView::Send_Mouse_Event_To_Plugin (','CMiniWindow * CMUSHView::Mouse_Over_Miniwindow')
a=send.index('CMUSHclientDoc* pDoc = GetDocument();')
b=send.index('if (m_sPluginID.empty ())',a)
send=send[:a]+'WorldOptions *pDoc=this;\n'+send[b:]
parts.append(send.replace('CMUSHView::Send_Mouse_Event_To_Plugin','WorldOptions::SendHotspotEvent')
                 .replace('long Flags,\n                                            bool dont_modify_flags','long Flags')
                 .replace('if (!pPlugin->m_bEnabled)','if (!pPlugin->m_bEnabled || !pPlugin->m_ScriptEngine)'))
layout = section('mushview.cpp','  MiniWindowVectorIterator mwit;\n\n  // record here',
                 '  } // end of CMUSHView::Calculate_MiniWindow_Rectangles')
parts.append('void WorldOptions::LayoutMiniWindows(MiniRect clientrect, MiniRect ownerrect,bool bUnderneath){\n'
             +layout.replace('pDoc->','').replace('MiniWindowVectorIterator','MiniWindowOrder::iterator')
                    .replace('CPoint','MiniPoint').replace('CRect','MiniRect')+'}')
flags= '\n'.join(
    line for line in (root/'miniwindow.h').read_text().splitlines() if line.startswith('#define MINIWINDOW_'))
flags+='\n'+'\n'.join(line for line in (root/'mushview.h').read_text().splitlines() if line.startswith('#define MW_MOUSE_'))
(out/'miniwindow_flags.h').write_text(flags + """
enum {
    PS_SOLID=0, PS_DASH=1, PS_DOT=2, PS_DASHDOT=3, PS_DASHDOTDOT=4, PS_NULL=5,
    PS_INSIDEFRAME=6, PS_STYLE_MASK=15, PS_ENDCAP_ROUND=0, PS_ENDCAP_SQUARE=256,
    PS_ENDCAP_FLAT=512, PS_ENDCAP_MASK=0xf00, PS_JOIN_ROUND=0, PS_JOIN_BEVEL=4096,
    PS_JOIN_MITER=8192, PS_JOIN_MASK=0xf000,
    EDGE_RAISED=5, EDGE_ETCHED=6, EDGE_BUMP=9, EDGE_SUNKEN=10,
    BF_TOPLEFT=3, BF_TOPRIGHT=6, BF_BOTTOMLEFT=9, BF_BOTTOMRIGHT=12, BF_RECT=15,
    BF_DIAGONAL_ENDTOPLEFT=0x13, BF_DIAGONAL_ENDTOPRIGHT=0x16,
    BF_DIAGONAL_ENDBOTTOMLEFT=0x19, BF_DIAGONAL_ENDBOTTOMRIGHT=0x1c,
    BF_MIDDLE=0x0800, BF_SOFT=0x1000, BF_FLAT=0x4000, BF_MONO=0x8000,
    ANSI_CHARSET=0, SYMBOL_CHARSET=2,
    FF_DONTCARE=0, FF_ROMAN=0x10, FF_SWISS=0x20, FF_MODERN=0x30,
    FF_SCRIPT=0x40, FF_DECORATIVE=0x50, DEFAULT_PITCH=0, FIXED_PITCH=1,
    VARIABLE_PITCH=2, MONO_FONT=8, TRUETYPE_FONTTYPE=4
};
""")
# Keep the original bottom-up, DWORD-aligned BGR loops, including their
# traversal order for seeded noise and dissolve.
blend=section('miniwindow.cpp','  // precompute cos table','  // copy result back')
merge=section('miniwindow.cpp','long CMiniWindow::MergeImageAlpha(', '  // copy result back')
merge=merge[merge.index('#define Blend_Mask'):]
filters=section('miniwindow.cpp','static void GeneralFilter (','// see also:  CMUSHclientDoc::FilterPixel')
filters=filters.replace('__int64','long long').replace('int iLastByte','long iLastByte')
filters=filters.replace(' - 6, 0)', ' - 6, 0L)').replace(' + 6, 0)', ' + 6, 0L)')
filters=filters.replace('row - 2, 0)', 'row - 2, 0L)').replace('row + 3, 0)', 'row + 3, 0L)')
filters=filters.replace('total / iDivisor, 0), 255)', 'total / iDivisor, 0.0), 255.0)')
apply_filter=section('miniwindow.cpp','   switch (Operation)','  // copy result back')
(out/'miniwindow_effects.inc').write_text(
    '#undef Blend_It\n#undef Colour_Op\n'+section('miniwindow.cpp','#define Blend_It(Op)','// see also: CMUSHclientDoc::BlendPixel')+
    'static long blendRows(unsigned char *pA,unsigned char *pB,long iHeight,long perline,short Mode,double Opacity){\n'
    '  long i,row,count=iHeight*perline;\n'+blend+'return eOK;\n}\n#undef Blend_It\n#undef Colour_Op\n'+
    'static long mergeRows(unsigned char *pA,unsigned char *pB,unsigned char *pM,long iHeight,long perline,'
    'COLORREF opaque,short Mode,double Opacity){ long i,count=iHeight*perline;\n'+
    merge.replace('COLORREF opaque = ::GetPixel (A_DC, 0, 0);','')+'return eOK;\n}\n#undef Blend_Mask\n'+
    filters+'static long filterRows(unsigned char *pA,long iWidth,long iHeight,short Operation,double Options){\n'+
    apply_filter+'return eOK;\n}')
brushes=section('miniwindow.cpp','long ValidateBrushStyle (','  br.CreateBrushIndirect')
patterns=re.findall(r'WORD\s+wBits\[\] = \{([^}]+)\}',brushes)
assert len(patterns)==5
(out/'miniwindow_patterns.inc').write_text(',\n'.join('{'+row+'}' for row in patterns))
(out/'miniwindow_pen.inc').write_text(section('miniwindow.cpp','static long ValidatePenStyle (','long ValidateBrushStyle ('))
(out/'miniwindow_original.inc').write_text('\n#define VARIANT NativeStringVariant\n'
    '#define COleSafeArray NativeValueArray\n#define COleVariant NativeStringVariant\n'
    'using std::pair; using std::make_pair;\n'+'\n'.join(parts))
