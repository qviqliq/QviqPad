// Common dialogs use native controls for input, selection, tab order and IME.
// All coordinates passed by builders are logical pixels at 96 dpi.
enum { NOTICE, FIND_PANEL, REPLACE_PANEL, FONT_PANEL, OPEN_PANEL, SAVE_PANEL, PRINT_PANEL };
enum { PRIMARY=501, SECONDARY, BACK, NEXT, MATCH_CASE, WHOLE, INPUT1, INPUT2, LISTING,
       DROPDOWN, NATIVE_PICKER, PARENT_DIR, PLACES, BOLD_FACE, ITALIC_FACE, FONT_SAMPLE, GO_DIR };
typedef struct Panel {
 Prompt style;
 HWND dlg,focus;
 int kind,width,height,primary,def,flags,mainAction,altAction,closeAction;
 const WCHAR *titleText,*message;
 DWORD searchFlags;
 struct { RECT rc; const WCHAR *caption; } labels[12];
 int labelCount;
 LOGFONTW face;
 HFONT sample;
 WCHAR *folder;
 DWORD filter;
 HDC printer;
 int copies;
} Panel;
static Panel searchState;
static int panelDialog(Panel *s,HWND owner);
static int notice(HWND parent,const WCHAR *text,UINT flags);
static HWND item(Panel *s,int id){return GetDlgItem(s->dlg,id);}
static int checked(Panel *s,int id){return GetPropW(item(s,id),L"Checked")!=NULL;}
static void setCheck(Panel *s,int id,int on){
 HWND b=item(s,id);if(on)SetPropW(b,L"Checked",(HANDLE)1);else RemovePropW(b,L"Checked");
 InvalidateRect(b,NULL,FALSE);
}
static void panelLabel(Panel *s,int x,int y,int w,const WCHAR *caption){
 int i=s->labelCount++;s->labels[i].rc=(RECT){D(x),D(y),D(x+w),D(y+21)};s->labels[i].caption=caption;
}
static HWND actionButton(Panel *s,int id,int x,int y,int w,int h,const WCHAR *txt){
 HWND b=promptControl(s->dlg,&s->style,id,D(x),D(y),D(w),D(h));
 if(txt)SetWindowTextW(b,txt);return b;
}
static void inputMenu(HWND h,int x,int y){
 HMENU m=CreatePopupMenu();DWORD a,b;SendMessageW(h,EM_GETSEL,(WPARAM)&a,(LPARAM)&b);
 AppendMenuW(m,SendMessageW(h,EM_CANUNDO,0,0)?0:MF_GRAYED,1,L"Отменить\tCtrl+Z");
 AppendMenuW(m,MF_SEPARATOR,0,NULL);
 AppendMenuW(m,a==b?MF_GRAYED:0,2,L"Вырезать\tCtrl+X");
 AppendMenuW(m,a==b?MF_GRAYED:0,3,L"Копировать\tCtrl+C");
 AppendMenuW(m,IsClipboardFormatAvailable(CF_UNICODETEXT)?0:MF_GRAYED,4,L"Вставить\tCtrl+V");
 AppendMenuW(m,0,5,L"Выделить всё\tCtrl+A");
 if(x==-1&&y==-1){RECT r;GetWindowRect(h,&r);x=r.left;y=r.bottom;}
 int cmd=trackChoices(GetParent(h),m,0,x,y);DestroyMenu(m);
 if(cmd==5)SendMessageW(h,EM_SETSEL,0,-1);
 else if(cmd>0&&cmd<5){UINT msgs[]={0,WM_UNDO,WM_CUT,WM_COPY,WM_PASTE};SendMessageW(h,msgs[cmd],0,0);}
}
static LRESULT CALLBACK inputProc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data){
 Panel *s=(Panel*)data;
 if(m==WM_CONTEXTMENU&&id!=LISTING){inputMenu(h,GET_X_LPARAM(l),GET_Y_LPARAM(l));return 0;}
 if(m==WM_KEYDOWN&&w=='A'&&GetKeyState(VK_CONTROL)<0){
  if(id!=LISTING)SendMessageW(h,EM_SETSEL,0,-1);
  else if(s->kind==OPEN_PANEL){
   int n=(int)SendMessageW(h,LB_GETCOUNT,0,0);
   for(int i=0;i<n;i++)SendMessageW(h,LB_SETSEL,!SendMessageW(h,LB_GETITEMDATA,i,0),i);
   SendMessageW(s->dlg,WM_COMMAND,MAKEWPARAM(LISTING,LBN_SELCHANGE),(LPARAM)h);
  }
  return 0;
 }
 if(m==WM_SETFOCUS||m==WM_KILLFOCUS)InvalidateRect(s->dlg,NULL,FALSE);
 if(m==WM_GETDLGCODE&&w==VK_RETURN)return DLGC_WANTMESSAGE;
 if(m==WM_KEYDOWN&&w==VK_RETURN){
  int cmd=s->primary;
  if(id==INPUT1&&(s->kind==OPEN_PANEL||s->kind==SAVE_PANEL))cmd=GO_DIR;
  if(id==LISTING&&s->kind==OPEN_PANEL)cmd=PRIMARY;
  if((s->kind==FIND_PANEL||s->kind==REPLACE_PANEL)&&GetKeyState(VK_SHIFT)<0)cmd=BACK;
  PostMessageW(s->dlg,WM_COMMAND,cmd,0);return 0;
 }
 if(m==WM_SYSKEYDOWN&&w==VK_F4){PostMessageW(s->dlg,WM_CLOSE,0,0);return 0;}
 return DefSubclassProc(h,m,w,l);
}
static HWND inputBox(Panel *s,int id,int x,int y,int w,const WCHAR *text,int limit){
 HWND h=CreateWindowExW(0,L"EDIT",text,WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_AUTOHSCROLL,
  D(x+10),D(y+8),D(w-20),D(21),s->dlg,(HMENU)(INT_PTR)id,inst,NULL);
 SendMessageW(h,WM_SETFONT,(WPARAM)ui,0);SendMessageW(h,EM_SETLIMITTEXT,limit,0);
 SetWindowSubclass(h,inputProc,id,(DWORD_PTR)s);
 return h;
}
static HWND listing(Panel *s,int x,int y,int w,int h,int multi){
 HWND list=CreateWindowExW(0,L"LISTBOX",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|WS_VSCROLL|
  LBS_OWNERDRAWFIXED|LBS_HASSTRINGS|LBS_NOTIFY|LBS_NOINTEGRALHEIGHT|LBS_SORT|(multi?LBS_EXTENDEDSEL:0),
  D(x+6),D(y+6),D(w-12),D(h-12),s->dlg,(HMENU)LISTING,inst,NULL);
 SendMessageW(list,WM_SETFONT,(WPARAM)toolbarFont,0);SendMessageW(list,LB_SETITEMHEIGHT,0,D(30));
 SetWindowSubclass(list,inputProc,LISTING,(DWORD_PTR)s);
 return list;
}
static void panelField(Panel *s,HDC dc,int id){
 HWND h=item(s,id);if(!h)return;
 RECT r;GetWindowRect(h,&r);MapWindowPoints(NULL,s->dlg,(POINT*)&r,2);
 InflateRect(&r,D(id==LISTING?6:10),D(id==LISTING?6:8));
 DWORD col=GetFocus()==h?accent():line();
 buttonSurface(dc,r,9,bar(),col);InflateRect(&r,-1,-1);buttonSurface(dc,r,8,col,paper());
}
static void panelBackground(Panel *s,HDC target){
 RECT bounds;GetClientRect(s->dlg,&bounds);
 Plane p;if(!planeNew(&p,target,bounds.right,bounds.bottom))return;
 HDC dc=p.dc;fill(dc,bounds,bar());
 int w=p.w;
 label(dc,(RECT){D(46),D(3),w-D(52),D(47)},L"QviqPad",saveFont,muted(),DT_LEFT);
 label(dc,(RECT){D(21),D(47),w-D(14),D(80)},s->titleText,s->style.heading,ink(),DT_LEFT);
 for(int i=0;i<s->labelCount;i++)label(dc,s->labels[i].rc,s->labels[i].caption,statusFont,muted(),DT_LEFT);
 if(s->kind==NOTICE){
  RECT msg={D(23),D(90),w-D(22),p.h-D(69)};HFONT old=SelectObject(dc,ui);
  SetBkMode(dc,TRANSPARENT);SetTextColor(dc,ink());
  DrawTextW(dc,s->message,-1,&msg,DT_LEFT|DT_TOP|DT_WORDBREAK|DT_NOPREFIX|DT_EDITCONTROL);
  SelectObject(dc,old);
 }
 if(s->kind==FONT_PANEL&&s->sample){
  RECT r={D(22),D(331),w-D(22),D(380)};
  label(dc,r,L"Пример текста   Aa  Бб   0123456789",s->sample,ink(),DT_LEFT);
 }
 skin(&p,&s->style,(POINT){0},0,0,0,0,bar());
 panelField(s,dc,INPUT1);panelField(s,dc,INPUT2);panelField(s,dc,LISTING);
 // Input controls stay on solid islands over the backdrop.
 if(s->style.blur){
  GdiFlush();
  int fields[]={INPUT1,INPUT2,LISTING};
  for(int i=0;i<3;i++){
   HWND h=item(s,fields[i]);if(!h)continue;
   RECT r;GetWindowRect(h,&r);MapWindowPoints(NULL,s->dlg,(POINT*)&r,2);
   InflateRect(&r,D(i==2?6:10),D(i==2?6:8));
   for(int y=max(0,r.top);y<min(p.h,r.bottom);y++)for(int x=max(0,r.left);x<min(p.w,r.right);x++){
    DWORD *v=p.bits+y*p.w+x;if((*v>>24)==0)*v|=0xff000000;
   }
  }
 }
 HICON icon=(HICON)GetClassLongPtrW(win,GCLP_HICON);
 if(icon)DrawIconEx(dc,D(20),D(14),icon,D(20),D(20),0,NULL,DI_NORMAL);
 if(!s->style.blur)outline(dc,bounds,line());
 BitBlt(target,0,0,w,p.h,dc,0,0,SRCCOPY);planeFree(&p);
}
static void panelItem(Panel *s,DRAWITEMSTRUCT *di){
 if(di->itemID==(UINT)-1)return;
 int row=(int)di->itemID;HWND list=di->hwndItem;
 int lengthChars=(int)SendMessageW(list,LB_GETTEXTLEN,row,0);
 if(lengthChars<0||lengthChars>1024)return;
 WCHAR name[1025];SendMessageW(list,LB_GETTEXT,row,(LPARAM)name);
 int selected=!!(di->itemState&ODS_SELECTED);
 RECT r=di->rcItem;HDC dc=di->hDC;
 DWORD bg=selected?tint():paper(),fg=selected?accent():ink();
 fill(dc,r,paper());
 if(selected)buttonSurface(dc,r,6,paper(),tint());
 r.left+=D(9);r.right-=D(9);
 if(s->kind==OPEN_PANEL||s->kind==SAVE_PANEL){
  int folder=!!di->itemData;
  mark(dc,folder?1:9,r.left+D(9),(r.bottom+r.top)/2,16,folder?accent():muted(),bg);r.left+=D(28);
 }
 label(dc,r,name,toolbarFont,fg,DT_LEFT);
 if(di->itemState&ODS_FOCUS)DrawFocusRect(dc,&di->rcItem);
}
static void panelButton(Panel *s,DRAWITEMSTRUCT *di){
 int id=di->CtlID;
 if(id==PROMPT_X){promptButton(s->dlg,&s->style,di);return;}
 RECT r=di->rcItem;Plane p;if(!planeNew(&p,di->hDC,r.right,r.bottom))return;
 POINT at={0};MapWindowPoints(di->hwndItem,s->dlg,&at,1);
 int focus=(di->itemState&ODS_FOCUS)&&!(di->itemState&ODS_NOFOCUSRECT);
 int hover=id==s->style.hot,down=!!(di->itemState&ODS_SELECTED);
 int toggle=id==MATCH_CASE||id==WHOLE||id==BOLD_FACE||id==ITALIC_FACE;
 int on=toggle&&checked(s,id),primary=id==s->primary;
 int quiet=id==NATIVE_PICKER||id==IDCANCEL||toggle;
 DWORD bg=primary?cobalt():on?tint():quiet?bar():(dark?RGB(34,49,74):paper());
 DWORD fg=primary?RGB(255,255,255):on||id==NATIVE_PICKER?accent():ink();
 if(hover||down)bg=blend(bg,primary?RGB(8,47,135):tint(),down?200:108);
 int shape=quiet&&!on&&!hover&&!down?0:2;
 fill(p.dc,r,s->style.material?bg:bar());
 RECT box=r;InflateRect(&box,-D(4),-D(4));
 if(!s->style.material&&shape){
  if(!primary&&!quiet){
   buttonSurface(p.dc,box,9,bar(),line());InflateRect(&box,-1,-1);
   buttonSurface(p.dc,box,8,line(),bg);
  }else buttonSurface(p.dc,box,9,bar(),bg);
 }
 WCHAR titleText[1024];GetWindowTextW(di->hwndItem,titleText,ARRAYSIZE(titleText));
 int leftAlign=toggle||id==DROPDOWN;
 if(toggle){
  RECT tick={D(11),r.bottom/2-D(7),D(25),r.bottom/2+D(7)};
  buttonSurface(p.dc,tick,4,bg,on?cobalt():muted());
  if(on)mark(p.dc,30,D(18),r.bottom/2,13,RGB(255,255,255),cobalt());
  else{InflateRect(&tick,-1,-1);buttonSurface(p.dc,tick,3,muted(),bg);}
 }
 if(id==DROPDOWN||id==PLACES)mark(p.dc,12,r.right-D(20),r.bottom/2,15,muted(),bg);
 RECT content={D(toggle?32:leftAlign?14:7),0,r.right-D(id==DROPDOWN||id==PLACES?33:7),r.bottom};
 if(id==PARENT_DIR||id==GO_DIR||id==BACK)mark(p.dc,id==GO_DIR?31:26,r.right/2,r.bottom/2,17,ink(),bg);
 else label(p.dc,content,titleText,primary?saveFont:toolbarFont,fg,leftAlign?DT_LEFT:DT_CENTER);
 if(focus)outline(p.dc,(RECT){1,1,r.right-1,r.bottom-1},accent());
 skin(&p,&s->style,at,shape,primary,hover,down,bg);
 BitBlt(di->hDC,0,0,r.right,r.bottom,p.dc,0,0,SRCCOPY);planeFree(&p);
}
static int fromButton(Panel *s,int button,HMENU m){
 RECT r;GetWindowRect(item(s,button),&r);
 int cmd=trackChoices(s->dlg,m,0,r.left,r.bottom);
 DestroyMenu(m);return cmd;
}
static void createSearch(Panel *s){
 int replace=s->kind==REPLACE_PANEL,dy=replace?72:0;
 panelLabel(s,22,89,310,L"Найти в документе");
 s->focus=inputBox(s,INPUT1,22,115,319,findbuf,1023);
 SendMessageW(s->focus,EM_SETSEL,0,-1);
 actionButton(s,BACK,345,111,45,45,L"Найти выше");
 actionButton(s,NEXT,390,111,62,45,L"Далее");
 if(replace){
  panelLabel(s,22,161,200,L"Заменить на");
  inputBox(s,INPUT2,22,187,426,repl,1023);
 }
 actionButton(s,MATCH_CASE,12,160+dy,180,40,L"Учитывать регистр");
 actionButton(s,WHOLE,197,160+dy,174,40,L"Слово целиком");
 setCheck(s,MATCH_CASE,fr.Flags&FR_MATCHCASE);setCheck(s,WHOLE,fr.Flags&FR_WHOLEWORD);
 if(replace){
  actionButton(s,SECONDARY,174,282,141,46,L"Заменить все");
  actionButton(s,PRIMARY,316,282,136,46,L"Заменить");
 }
}
static int searchCommand(Panel *s,int id){
 if(id!=BACK&&id!=NEXT&&id!=PRIMARY&&id!=SECONDARY)return 0;
 GetDlgItemTextW(s->dlg,INPUT1,findbuf,1024);
 if(!*findbuf){SetFocus(s->focus);return 1;}
 if(s->kind==REPLACE_PANEL)GetDlgItemTextW(s->dlg,INPUT2,repl,1024);
 fr.Flags=(id==BACK?0:FR_DOWN)|(checked(s,MATCH_CASE)?FR_MATCHCASE:0)|(checked(s,WHOLE)?FR_WHOLEWORD:0);
 PostMessageW(win,FIRE,id==PRIMARY?25:id==SECONDARY?26:24,0);return 1;
}
static int CALLBACK listFont(const LOGFONTW *f,const TEXTMETRICW *metric,DWORD type,LPARAM data){
 HWND list=(HWND)data;
 if(f->lfFaceName[0]!='@'&&SendMessageW(list,LB_FINDSTRINGEXACT,-1,(LPARAM)f->lfFaceName)==LB_ERR)
  SendMessageW(list,LB_ADDSTRING,0,(LPARAM)f->lfFaceName);
 return 1;
}
static void sampleFace(Panel *s){
 if(!item(s,INPUT2))return;
 LOGFONTW f=s->face;
 GetDlgItemTextW(s->dlg,INPUT1,f.lfFaceName,LF_FACESIZE);
 int pt=GetDlgItemInt(s->dlg,INPUT2,NULL,FALSE);
 f.lfHeight=-MulDiv(max(6,min(100,pt)),dpi,72);
 f.lfWeight=checked(s,BOLD_FACE)?FW_BOLD:FW_NORMAL;f.lfItalic=checked(s,ITALIC_FACE);
 f.lfWidth=0;s->face=f;
 f.lfHeight=max(-D(30),f.lfHeight);
 if(s->sample)DeleteObject(s->sample);
 s->sample=CreateFontIndirectW(&f);InvalidateRect(s->dlg,NULL,FALSE);
}
static void createFonts(Panel *s){
 panelLabel(s,22,88,240,L"Гарнитура");panelLabel(s,384,88,116,L"Размер, пт");
 s->focus=inputBox(s,INPUT1,22,112,348,s->face.lfFaceName,LF_FACESIZE-1);
 WCHAR n[12];swprintf_s(n,12,L"%d",MulDiv(abs(s->face.lfHeight),72,dpi));
 inputBox(s,INPUT2,384,112,104,n,3);
 HWND list=listing(s,22,160,348,160,0);
 HDC dc=GetDC(s->dlg);LOGFONTW q={0};q.lfCharSet=DEFAULT_CHARSET;
 EnumFontFamiliesExW(dc,&q,listFont,(LPARAM)list,0);ReleaseDC(s->dlg,dc);
 SendMessageW(list,LB_SELECTSTRING,-1,(LPARAM)s->face.lfFaceName);
 actionButton(s,BOLD_FACE,375,160,132,40,L"Жирный");
 actionButton(s,ITALIC_FACE,375,203,132,40,L"Курсив");
 setCheck(s,BOLD_FACE,s->face.lfWeight>=600);setCheck(s,ITALIC_FACE,s->face.lfItalic);
 sampleFace(s);
 actionButton(s,IDCANCEL,233,390,112,46,L"Отмена");
 actionButton(s,PRIMARY,346,390,146,46,L"Применить");
}
static void fontCommand(Panel *s,int id,int event){
 HWND list=item(s,LISTING);
 if(id==LISTING&&event==LBN_SELCHANGE){
  int idx=(int)SendMessageW(list,LB_GETCURSEL,0,0);
  if(idx>=0){WCHAR f[LF_FACESIZE];SendMessageW(list,LB_GETTEXT,idx,(LPARAM)f);SetDlgItemTextW(s->dlg,INPUT1,f);}
 }else if((id==INPUT1||id==INPUT2)&&event==EN_CHANGE){
  sampleFace(s);
  if(id==INPUT1)SendMessageW(list,LB_SELECTSTRING,-1,(LPARAM)s->face.lfFaceName);
 }else if(id==PRIMARY||(id==LISTING&&event==LBN_DBLCLK)){
  sampleFace(s);
  int pt=GetDlgItemInt(s->dlg,INPUT2,NULL,FALSE);
  if(pt<6||pt>100||SendMessageW(list,LB_FINDSTRINGEXACT,-1,(LPARAM)s->face.lfFaceName)==LB_ERR){
   notice(s->dlg,L"Выберите установленный шрифт и размер от 6 до 100 пунктов.",MB_ICONWARNING);return;
  }
  EndDialog(s->dlg,IDOK);
 }
}

#include "pickers.h"
static void buildPanel(Panel *s){
 switch(s->kind){
 case NOTICE:{
  int y=s->height-60;
  if(s->altAction)actionButton(s,s->altAction,s->width-276,y,112,45,s->altAction==IDNO?L"Нет":L"Отмена");
  actionButton(s,s->mainAction,s->width-164,y,146,45,s->mainAction==IDYES?L"Да":s->mainAction==IDRETRY?L"Повторить":L"ОК");
  s->focus=item(s,s->def);break;
 }
 case FIND_PANEL:case REPLACE_PANEL:createSearch(s);break;
 case FONT_PANEL:createFonts(s);break;
 case OPEN_PANEL:case SAVE_PANEL:createFiles(s);break;
 case PRINT_PANEL:createPrint(s);break;
 }
 actionButton(s,PROMPT_X,s->width-47,5,38,38,L"Закрыть");
}
static void refreshSearch(void){
 if(!IsWindow(searchBox)||searchBox!=searchState.dlg)return;
 promptMaterial(searchBox,&searchState.style);
 RedrawWindow(searchBox,NULL,NULL,RDW_INVALIDATE|RDW_ALLCHILDREN);
}
static int isSearch(Panel *s){return s->kind==FIND_PANEL||s->kind==REPLACE_PANEL;}
static INT_PTR CALLBACK panelProc(HWND dlg,UINT m,WPARAM w,LPARAM l){
 Panel *s=(Panel*)promptData(dlg);
 if(m==WM_INITDIALOG){
  s=(Panel*)l;SetWindowLongPtrW(dlg,DWLP_USER,(LONG_PTR)s);
  s->dlg=dlg;s->style.heading=font(21,600,L"Segoe UI Semibold");
  SetWindowTextW(dlg,s->titleText);
  HWND owner=GetWindow(dlg,GW_OWNER);
  RECT parent;GetWindowRect(owner,&parent);
  MONITORINFO mi={sizeof(mi)};GetMonitorInfoW(MonitorFromWindow(owner,MONITOR_DEFAULTTONEAREST),&mi);
  RECT area=mi.rcWork;
  if(s->kind==OPEN_PANEL||s->kind==SAVE_PANEL){
   s->height=min(s->height,MulDiv(area.bottom-area.top,96,dpi)-8);
   s->width=min(s->width,MulDiv(area.right-area.left,96,dpi)-8);
  }
  int width=D(s->width),height=D(s->height);
  int left=isSearch(s)?parent.right-width-D(28):(parent.left+parent.right-width)/2;
  int top=isSearch(s)?parent.top+D(132):(parent.top+parent.bottom-height)/2;
  left=max(area.left,min(area.right-width,left));top=max(area.top,min(area.bottom-height,top));
  SetWindowPos(dlg,NULL,left,top,width,height,SWP_NOZORDER|SWP_NOACTIVATE);
  s->style.height=height;promptMaterial(dlg,&s->style);
  buildPanel(s);
  SendMessageW(dlg,WM_CHANGEUISTATE,MAKEWPARAM(UIS_SET,UISF_HIDEFOCUS),0);
  if(s->focus)SetFocus(s->focus);
  return FALSE;
 }
 if(!s)return FALSE;
 switch(m){
 case WM_ERASEBKGND:return TRUE;
 case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(dlg,&ps);panelBackground(s,dc);EndPaint(dlg,&ps);return TRUE;}
 case WM_MEASUREITEM:((MEASUREITEMSTRUCT*)l)->itemHeight=D(30);return TRUE;
 case WM_DRAWITEM:
  if(w==LISTING)panelItem(s,(DRAWITEMSTRUCT*)l);
  else panelButton(s,(DRAWITEMSTRUCT*)l);
  return TRUE;
 case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:{
  HDC dc=(HDC)w;SetTextColor(dc,ink());SetBkColor(dc,paper());SetDCBrushColor(dc,paper());
  return (INT_PTR)GetStockObject(DC_BRUSH);
 }
 case WM_LBUTTONDOWN:
  if(GET_Y_LPARAM(l)<D(46)){POINT pt;GetCursorPos(&pt);ReleaseCapture();SendMessageW(dlg,WM_NCLBUTTONDOWN,HTCAPTION,MAKELPARAM(pt.x,pt.y));}
  return TRUE;
 case WM_CLOSE:
  if(isSearch(s)){DestroyWindow(dlg);SetFocus(edit);}
  else EndDialog(dlg,s->closeAction?s->closeAction:IDCANCEL);
  return TRUE;
 case WM_COMMAND:{
  int id=LOWORD(w),event=HIWORD(w);
  if(id==IDOK)id=s->primary;
  if(id==PROMPT_X||id==IDCANCEL){SendMessageW(dlg,WM_CLOSE,0,0);return TRUE;}
  if(id==NATIVE_PICKER){EndDialog(dlg,USE_SYSTEM);return TRUE;}
  if(id==MATCH_CASE||id==WHOLE||id==BOLD_FACE||id==ITALIC_FACE){
   setCheck(s,id,!checked(s,id));if(s->kind==FONT_PANEL)sampleFace(s);return TRUE;
  }
  if(s->kind==NOTICE){if(id==s->mainAction||id==s->altAction)EndDialog(dlg,id);}
  else if(isSearch(s))searchCommand(s,id);
  else if(s->kind==FONT_PANEL)fontCommand(s,id,event);
  else if(s->kind==PRINT_PANEL)printCommand(s,id);
  else fileCommand(s,id,event);
  return TRUE;
 }
 case WM_DESTROY:
  if(s->sample)DeleteObject(s->sample);
  if(s->style.heading)DeleteObject(s->style.heading);
  if(searchBox==dlg)searchBox=NULL;
  free(s->folder);s->folder=NULL;s->dlg=NULL;return TRUE;
 }
 return FALSE;
}
static int panelDialog(Panel *s,HWND owner){
 if(useNativeUI())return USE_SYSTEM;
 MONITORINFO mi={sizeof(mi)};GetMonitorInfoW(MonitorFromWindow(owner,MONITOR_DEFAULTTONEAREST),&mi);
 int file=s->kind==SAVE_PANEL||s->kind==OPEN_PANEL;
 if(D(file?550:s->width)>mi.rcWork.right-mi.rcWork.left||D(file?390:s->height)>mi.rcWork.bottom-mi.rcWork.top)return USE_SYSTEM;
 struct {DLGTEMPLATE dlg;WORD menuId,cls,titleId;} layout={0};
 layout.dlg.style=WS_POPUP|WS_CLIPCHILDREN|DS_NOIDLEMSG;layout.dlg.cx=250;layout.dlg.cy=180;
 if(isSearch(s)){
  HWND h=CreateDialogIndirectParamW(inst,&layout.dlg,owner,panelProc,(LPARAM)s);
  if(!h)return USE_SYSTEM;
  searchBox=h;ShowWindow(h,SW_SHOWNORMAL);SetFocus(s->focus);return IDOK;
 }
 INT_PTR result=DialogBoxIndirectParamW(inst,&layout.dlg,owner,panelProc,(LPARAM)s);
 return result==-1?USE_SYSTEM:(int)result;
}
static int notice(HWND parent,const WCHAR *text,UINT flags){
 int type=flags&MB_TYPEMASK;
 Panel s={.kind=NOTICE,.message=text,.width=452};
 s.mainAction=type==MB_YESNO?IDYES:type==MB_RETRYCANCEL?IDRETRY:IDOK;
 s.altAction=type==MB_YESNO?IDNO:type==MB_RETRYCANCEL?IDCANCEL:0;
 s.closeAction=s.altAction?s.altAction:IDOK;s.def=(flags&MB_DEFBUTTON2)?s.altAction:s.mainAction;
 s.primary=s.mainAction;
 s.titleText=type==MB_YESNO?L"Подтверждение":type==MB_RETRYCANCEL?L"Сохранение сеанса":
  (flags&MB_ICONMASK)==MB_ICONINFORMATION?L"Информация":L"Внимание";
 HDC dc=GetDC(parent);HFONT old=SelectObject(dc,ui);RECT rc={0,0,D(s.width-45),0};
 DrawTextW(dc,text,-1,&rc,DT_WORDBREAK|DT_NOPREFIX|DT_CALCRECT);
 SelectObject(dc,old);ReleaseDC(parent,dc);
 s.height=176+MulDiv(rc.bottom+2,96,dpi);
 int result=panelDialog(&s,parent);
 return result==USE_SYSTEM?MessageBoxW(parent,text,L"QviqPad",flags):result;
}
static int pickFile(int save){
 Panel s={.kind=save?SAVE_PANEL:OPEN_PANEL,.width=646,.height=552,.primary=PRIMARY,
  .titleText=save?L"Сохранить как":L"Открыть файл"};
 return panelDialog(&s,win);
}
static int pickFace(LOGFONTW *value){
 Panel s={.kind=FONT_PANEL,.width=510,.height=452,.primary=PRIMARY,.titleText=L"Шрифт",.face=*value};
 int rc=panelDialog(&s,win);if(rc==IDOK)*value=s.face;return rc;
}
static int pickPrinter(PRINTDLGW *pd,int *copies){
 Panel s={.kind=PRINT_PANEL,.width=470,.height=388,.primary=PRIMARY,.titleText=L"Печать",.copies=1};
 int rc=panelDialog(&s,win);
 if(rc==IDOK){pd->hDC=s.printer;*copies=s.copies;}
 return rc;
}
