// Shared rendering for the modal close prompt and its native push buttons.
// The dialog manager owns focus traversal, modality and owner reactivation.
#define PROMPT_X 101
typedef struct {
 int draft,hot,material,blur,height;
 POINT light;
 HFONT heading;
 HWND tooltip;
} Prompt;
static HFONT font(int size,int weight,const WCHAR *name);
static Prompt *promptData(HWND dlg){return (Prompt*)GetWindowLongPtrW(dlg,DWLP_USER);}
static const WCHAR *decisionName(int id){
 switch(id){
  case IDYES:return L"Сохранить";
  case 100:return L"Оставить черновик";
  case IDNO:return L"Не сохранять";
  case PROMPT_X:return L"Отменить закрытие";
  default:return L"Отмена";
 }
}
static const WCHAR *decisionDetail(int id){
 switch(id){
  case IDYES:return *path?L"Записать изменения в файл":L"Выбрать имя и папку для файла";
  case 100:return L"Вернуться к правкам при следующем запуске";
  default:return L"Закрыть вкладку и отбросить изменения";
 }
}
static void promptBackground(HWND dlg,Prompt *s,HDC target){
 RECT rc;GetClientRect(dlg,&rc);
 int w=rc.right,h=rc.bottom;
 Plane p;if(!planeNew(&p,target,w,h))return;
 HDC dc=p.dc;
 fill(dc,rc,bar());
 label(dc,(RECT){D(47),0,w-D(56),D(44)},L"QviqPad",saveFont,muted(),DT_LEFT);
 label(dc,(RECT){D(23),D(48),w-D(18),D(80)},L"Сохранить изменения?",s->heading,ink(),DT_LEFT);
 mark(dc,9,D(36),D(110),24,accent(),bar());
 label(dc,(RECT){D(58),D(88),w-D(25),D(110)},page->name,strong,ink(),DT_LEFT);
 RECT desc={D(58),D(110),w-D(24),D(131)};
 HFONT old=SelectObject(dc,statusFont);
 SetTextColor(dc,muted());SetBkMode(dc,TRANSPARENT);
 DrawTextW(dc,*path?path:L"Новый документ",-1,&desc,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX|DT_PATH_ELLIPSIS|DT_END_ELLIPSIS);
 SelectObject(dc,old);
 if(s->material){
  Lens field={w,h,0,0,0,0,0,bar(),h,s->light,!s->blur};
  glassLens(&p,field,(POINT){0,0});
 }
 HICON icon=(HICON)GetClassLongPtrW(win,GCLP_HICON);
 if(icon)DrawIconEx(dc,D(20),D(12),icon,D(20),D(20),0,NULL,DI_NORMAL);
 if(!s->blur){SetDCBrushColor(dc,line());FrameRect(dc,&rc,(HBRUSH)GetStockObject(DC_BRUSH));}
 BitBlt(target,0,0,w,h,dc,0,0,SRCCOPY);planeFree(&p);
}
static void promptButton(HWND dlg,Prompt *s,const DRAWITEMSTRUCT *di){
 int id=di->CtlID,primary=id==IDYES,hover=id==s->hot,down=!!(di->itemState&ODS_SELECTED);
 int focus=(di->itemState&ODS_FOCUS)&&!(di->itemState&ODS_NOFOCUSRECT);
 RECT r=di->rcItem;
 int w=r.right,h=r.bottom,minor=id==PROMPT_X||id==IDCANCEL;
 POINT at={0};MapWindowPoints(di->hwndItem,dlg,&at,1);
 Plane p;if(!planeNew(&p,di->hDC,w,h))return;
 HDC dc=p.dc;
 DWORD fg=primary?RGB(255,255,255):ink(),sub=primary?RGB(226,240,255):muted();
 DWORD bg=primary?cobalt():dark?RGB(34,49,74):paper();
 if(minor)bg=bar();
 if(hover||down)bg=blend(bg,primary?RGB(10,49,146):tint(),down?192:108);
 int shape=minor&&!hover&&!down?0:id==PROMPT_X?3:2;
 fill(dc,r,s->material?bg:bar());
 RECT box=r;InflateRect(&box,-D(4),-D(4));
 if(!s->material&&shape){
  if(!primary&&!minor){
   buttonSurface(dc,box,12,bar(),line());
   InflateRect(&box,-1,-1);
   buttonSurface(dc,box,11,line(),bg);
  }else buttonSurface(dc,box,minor?9:12,bar(),bg);
 }
 if(id==PROMPT_X){
  mark(dc,10,w/2,h/2,17,hover?ink():muted(),bg);
 }else if(id==IDCANCEL){
  label(dc,r,decisionName(id),saveFont,ink(),DT_CENTER);
 }else{
  DWORD glyph=primary?fg:id==100?accent():dark?RGB(255,145,155):RGB(191,52,70);
  mark(dc,primary?5:id==100?14:15,D(31),h/2,21,glyph,bg);
  label(dc,(RECT){D(55),h/2-D(22),w-D(15),h/2},decisionName(id),strong,fg,DT_LEFT);
  label(dc,(RECT){D(55),h/2,w-D(15),h/2+D(21)},decisionDetail(id),statusFont,sub,DT_LEFT);
 }
 if(focus){
  HPEN pen=CreatePen(PS_SOLID,max(1,D(2)),accent());
  HGDIOBJ prev=SelectObject(dc,pen),brush=SelectObject(dc,GetStockObject(HOLLOW_BRUSH));
  RoundRect(dc,1,1,w-1,h-1,D(27),D(27));
  SelectObject(dc,brush);SelectObject(dc,prev);DeleteObject(pen);
 }
 if(s->material){
  Lens lens={w,h,0,primary,hover,down,shape,bg,s->height,s->light,!s->blur};
  glassLens(&p,lens,at);
 }
 BitBlt(di->hDC,0,0,w,h,dc,0,0,SRCCOPY);planeFree(&p);
}
static LRESULT CALLBACK promptInput(HWND b,UINT m,WPARAM w,LPARAM l,UINT_PTR sub,DWORD_PTR data){
 HWND dlg=GetParent(b);Prompt *s=(Prompt*)data;
 int id=GetDlgCtrlID(b);
 if(m==WM_SETCURSOR){SetCursor(LoadCursorW(NULL,IDC_HAND));return TRUE;}
 if(m==WM_MOUSEMOVE){
  POINT at={GET_X_LPARAM(l),GET_Y_LPARAM(l)};MapWindowPoints(b,dlg,&at,1);
  if(s->hot!=id){
   TRACKMOUSEEVENT track={sizeof(track),TME_LEAVE,b,0};TrackMouseEvent(&track);
   s->hot=id;InvalidateRect(b,NULL,FALSE);
  }
  if(s->material&&(abs(at.x-s->light.x)+abs(at.y-s->light.y)>1)){
   s->light=at;InvalidateRect(b,NULL,FALSE);
  }
 }else if(m==WM_MOUSELEAVE){
  if(s->hot==id)s->hot=0;
  InvalidateRect(b,NULL,FALSE);
 }else if(m==WM_GETDLGCODE){
  LRESULT flags=DefSubclassProc(b,m,w,l);
  if(l&&((MSG*)l)->wParam==VK_RETURN)flags|=DLGC_WANTMESSAGE;
  return flags;
 }else if(m==WM_SYSKEYDOWN&&w==VK_F4){
  SendMessageW(dlg,WM_CLOSE,0,0);return 0;
 }else if(m==WM_KEYDOWN&&w==VK_RETURN){
  SendMessageW(b,BM_CLICK,0,0);return 0;
 }
 return DefSubclassProc(b,m,w,l);
}
static HWND promptControl(HWND dlg,Prompt *s,int id,int x,int y,int w,int h){
 DWORD style=WS_CHILD|WS_VISIBLE|BS_OWNERDRAW|(id==PROMPT_X?0:WS_TABSTOP);
 HWND b=CreateWindowExW(0,L"BUTTON",decisionName(id),style,x,y,w,h,dlg,(HMENU)(INT_PTR)id,inst,NULL);
 if(b)SetWindowSubclass(b,promptInput,1,(DWORD_PTR)s);
 return b;
}
static void promptMaterial(HWND dlg,Prompt *s){
 s->material=glassVisible;s->blur=0;
 BOOL night=dark;
 DwmSetWindowAttribute(dlg,DWMWA_USE_IMMERSIVE_DARK_MODE,&night,sizeof(night));
 int rounded=DWMWCP_ROUND;
 DwmSetWindowAttribute(dlg,DWMWA_WINDOW_CORNER_PREFERENCE,&rounded,sizeof(rounded));
 COLORREF border=line();DwmSetWindowAttribute(dlg,DWMWA_BORDER_COLOR,&border,sizeof(border));
 if(s->material&&acrylic){
  enum DWM_SYSTEMBACKDROP_TYPE type=DWMSBT_TRANSIENTWINDOW;
  MARGINS all={-1};
  s->blur=SUCCEEDED(DwmSetWindowAttribute(dlg,DWMWA_SYSTEMBACKDROP_TYPE,&type,sizeof(type)))&&
          SUCCEEDED(DwmExtendFrameIntoClientArea(dlg,&all));
 }
 if(!s->blur){
  enum DWM_SYSTEMBACKDROP_TYPE type=DWMSBT_AUTO;
  MARGINS none={0};
  DwmExtendFrameIntoClientArea(dlg,&none);
  DwmSetWindowAttribute(dlg,DWMWA_SYSTEMBACKDROP_TYPE,&type,sizeof(type));
 }
}
// Common Controls still manages tooltip timing, positioning and long paths.
static LRESULT CALLBACK tipProc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data){
 if(m==WM_PAINT){
  TOOLINFOW ti={sizeof(ti)};
  HIGHCONTRASTW hc={sizeof(hc)};
  SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0);
  if(!(hc.dwFlags&HCF_HIGHCONTRASTON)&&SendMessageW(h,TTM_GETCURRENTTOOLW,0,(LPARAM)&ti)){
   const WCHAR *tip=NULL;
   if(h==tool){
    int idx=GetDlgCtrlID((HWND)ti.uId)-205;
    if(idx>=0&&idx<ARRAYSIZE(tips))tip=tips[idx];
   }else if(page&&*path)tip=path;
   if(tip){
    RECT rc;GetClientRect(h,&rc);
    PAINTSTRUCT ps;HDC target=BeginPaint(h,&ps);
    Plane p;
    if(planeNew(&p,target,rc.right,rc.bottom)){
     fill(p.dc,rc,bar());RECT textRect=rc;InflateRect(&textRect,-D(5),-D(2));
     SetBkMode(p.dc,TRANSPARENT);SetTextColor(p.dc,ink());
     HGDIOBJ old=SelectObject(p.dc,statusFont);
     DrawTextW(p.dc,tip,-1,&textRect,DT_NOPREFIX|DT_CENTER|(h==tool?DT_VCENTER|DT_SINGLELINE:DT_WORDBREAK));
     SelectObject(p.dc,old);
     if(glassVisible){
      Lens lens={p.w,p.h,0,0,0,0,0,bar(),p.h,{0},1};
      glassLens(&p,lens,(POINT){0,0});
     }
     SetDCBrushColor(p.dc,line());FrameRect(p.dc,&rc,GetStockObject(DC_BRUSH));
     BitBlt(target,0,0,p.w,p.h,p.dc,0,0,SRCCOPY);planeFree(&p);
    }
    EndPaint(h,&ps);return 0;
   }
  }
 }
 return DefSubclassProc(h,m,w,l);
}
static void styleTip(HWND h){
 if(!h)return;
 RECT margin={D(6),D(3),D(6),D(3)};
 SendMessageW(h,TTM_SETMARGIN,0,(LPARAM)&margin);
 SendMessageW(h,WM_SETFONT,(WPARAM)statusFont,0);
 SetWindowSubclass(h,tipProc,1,0);
}
static INT_PTR CALLBACK promptProc(HWND dlg,UINT m,WPARAM w,LPARAM l){
 Prompt *s=promptData(dlg);
 if(m==WM_INITDIALOG){
  s=(Prompt*)l;SetWindowLongPtrW(dlg,DWLP_USER,(LONG_PTR)s);
  WCHAR caption[480];
  swprintf_s(caption,ARRAYSIZE(caption),L"QviqPad — Сохранить изменения в «%s»?",page->name);
  SetWindowTextW(dlg,caption);
  RECT parent;GetWindowRect(win,&parent);
  MONITORINFO mi={sizeof(mi)};GetMonitorInfoW(MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST),&mi);
  RECT area=mi.rcWork;
  int width=min(D(452),area.right-area.left),height=min(D(s->draft?402:336),area.bottom-area.top);
  int step=min(D(66),(height-D(204))/(s->draft?3:2));
  if(step<D(53)||width<D(330)){EndDialog(dlg,-1);return TRUE;}
  int x=min(area.right-width,max(area.left,(parent.left+parent.right-width)/2));
  int y=max(area.top,min(area.bottom-height,(parent.top+parent.bottom-height)/2));
  SetWindowPos(dlg,NULL,x,y,width,height,SWP_NOZORDER|SWP_NOACTIVATE);
  RECT client;GetClientRect(dlg,&client);width=client.right;s->height=client.bottom;
  promptMaterial(dlg,s);
  int left=D(18),span=width-left*2;
  HWND save=promptControl(dlg,s,IDYES,left,D(142),span,step);
  int row=D(142)+step;
  if(s->draft){
   if(!promptControl(dlg,s,100,left,row,span,step)){EndDialog(dlg,-1);return TRUE;}
   row+=step;
  }
  if(!save||!promptControl(dlg,s,IDNO,left,row,span,step)||
     !promptControl(dlg,s,IDCANCEL,width-D(121),row+step+D(5),D(103),D(42))||
     !promptControl(dlg,s,PROMPT_X,width-D(47),D(3),D(38),D(38))){
   EndDialog(dlg,-1);return TRUE;
  }
  if(*path){
   s->tooltip=CreateWindowExW(WS_EX_TOPMOST,TOOLTIPS_CLASS,NULL,WS_POPUP|TTS_ALWAYSTIP|TTS_NOPREFIX,
                            0,0,0,0,dlg,NULL,inst,NULL);
   styleTip(s->tooltip);
   TOOLINFOW ti={sizeof(ti)};ti.hwnd=dlg;ti.uId=1;ti.uFlags=TTF_SUBCLASS;
   ti.rect=(RECT){D(20),D(83),width-D(20),D(137)};ti.lpszText=path;
   SendMessageW(s->tooltip,TTM_SETMAXTIPWIDTH,0,D(530));
   SendMessageW(s->tooltip,TTM_ADDTOOLW,0,(LPARAM)&ti);
  }
  SendMessageW(dlg,WM_CHANGEUISTATE,MAKEWPARAM(UIS_SET,UISF_HIDEFOCUS),0);
  SetFocus(save);
  return FALSE;
 }
 if(!s)return FALSE;
 switch(m){
 case WM_PAINT:{
  PAINTSTRUCT ps;HDC dc=BeginPaint(dlg,&ps);promptBackground(dlg,s,dc);EndPaint(dlg,&ps);return TRUE;
 }
 case WM_ERASEBKGND:return TRUE;
 case WM_DRAWITEM:promptButton(dlg,s,(DRAWITEMSTRUCT*)l);return TRUE;
 case WM_LBUTTONDOWN:
  if(GET_Y_LPARAM(l)<D(46)){
   POINT at={GET_X_LPARAM(l),GET_Y_LPARAM(l)};ClientToScreen(dlg,&at);
   ReleaseCapture();SendMessageW(dlg,WM_NCLBUTTONDOWN,HTCAPTION,MAKELPARAM(at.x,at.y));
  }
  return TRUE;
 case WM_COMMAND:{
  if(HIWORD(w)!=BN_CLICKED)break;
  int id=LOWORD(w);
  if(id==PROMPT_X||id==IDCANCEL){EndDialog(dlg,IDCANCEL);return TRUE;}
  if(id==IDYES||id==IDNO||(id==100&&s->draft)){EndDialog(dlg,id);return TRUE;}
  break;
 }
 case WM_CLOSE:EndDialog(dlg,IDCANCEL);return TRUE;
 }
 return FALSE;
}
static int runPrompt(int allowDraft){
 struct {DLGTEMPLATE dlg;WORD menuId,cls,titleId;} layout={0};
 layout.dlg.style=WS_POPUP|WS_CLIPCHILDREN|DS_NOIDLEMSG;
 layout.dlg.cx=220;layout.dlg.cy=180;
 Prompt s={0};s.draft=allowDraft;
 s.heading=font(22,600,L"Segoe UI Semibold");
 INT_PTR result=DialogBoxIndirectParamW(inst,&layout.dlg,win,promptProc,(LPARAM)&s);
 if(s.heading)DeleteObject(s.heading);
 return (int)result;
}
