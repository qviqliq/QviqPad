// HMENU remains the source of truth for labels, shortcuts, checks and state.
// The custom popup never activates. The owner retains its selection and focus.
static int useNativeUI(void){
 HIGHCONTRASTW hc={sizeof(hc)};BOOL reader=FALSE;
 SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0);
 SystemParametersInfoW(SPI_GETSCREENREADER,0,&reader,0);
 return reader||(hc.dwFlags&HCF_HIGHCONTRASTON);
}
static void skin(Plane *p,Prompt *s,POINT origin,int shape,int on,int hover,int down,DWORD base){
 if(!s->material)return;
 Lens l={p->w,p->h,0,on,hover,down,shape,base,s->height,s->light,!s->blur};
 glassLens(p,l,origin);
}
static void outline(HDC dc,RECT r,DWORD c){
 SetDCBrushColor(dc,c);FrameRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
}
typedef struct {
 WCHAR text[700];int key,id,disabled,checked,separator,top,height;HMENU sub;
} MenuRow;
typedef struct {
 HWND hwnd;Prompt style;int count,w,h,selected,scroll,extent,icons;
 MenuRow *rows;
} Dropdown;
static int rowIcon(int id){
 switch(id){
 case 1:return 0;case 2:return 16;case 3:return 1;case 4:return 5;case 5:return 8;
 case 6:return 17;case 9:return 10;case 7:return 18;case 10:return 19;case 11:return 20;
 case 12:return 21;case 13:return 22;case 14:return 23;case 15:return 15;case 16:return 24;case 17:return 14;
 case 20:return 2;case 21:case 37:return 25;case 22:case 38:return 26;case 23:return 27;
 case 32:return 28;case 33:return 11;case 34:return 29;case 35:return 14;
 default:return id>=1000&&id<2000?9:-1;
 }
}
static int menuHit(Dropdown *d,POINT pos){
 ScreenToClient(d->hwnd,&pos);
 if(pos.x<0||pos.x>=d->w||pos.y<0||pos.y>=d->h)return -2;
 for(int i=0;i<d->count;i++){
  MenuRow *r=d->rows+i;
  if(pos.y+d->scroll>=r->top&&pos.y+d->scroll<r->top+r->height)
   return r->separator||r->disabled?-1:i;
 }
 return -1;
}
static void chooseRow(Dropdown *d,int index){
 if(index==d->selected)return;
 d->selected=index;
 if(index>=0){
  MenuRow *r=d->rows+index;
  d->scroll=max(0,max(r->top+r->height+D(6)-d->h,min(d->scroll,r->top-D(6))));
 }
 if(d->hwnd)InvalidateRect(d->hwnd,NULL,FALSE);
}
static void stepRow(Dropdown *d,int step){
 int idx=d->selected<0?(step>0?-1:0):d->selected;
 for(int i=0;i<d->count;i++){
  idx=(idx+step+d->count)%d->count;
  if(!d->rows[idx].separator&&!d->rows[idx].disabled){chooseRow(d,idx);break;}
 }
}
static void drawDropdown(Dropdown *d,HDC dc){
 Plane p;if(!planeNew(&p,dc,d->w,d->h))return;
 RECT all={0,0,p.w,p.h};fill(p.dc,all,bar());
 int selected=d->selected;
 Plane highlight={0};int cut=D(4),highlightY=0;
 for(int i=0;i<d->count;i++){
  MenuRow *r=d->rows+i;int y=r->top-d->scroll,cy=y+r->height/2;
  if(y>=p.h||y+r->height<=0)continue;
  if(r->separator){fill(p.dc,(RECT){D(14),cy,p.w-D(14),cy+1},line());continue;}
  int hot=selected==i,ic=rowIcon(r->id);
  DWORD fg=r->disabled?blend(muted(),bar(),90):hot?accent():ink();
  DWORD secondary=r->disabled?fg:hot?accent():muted();
  DWORD bg=hot?tint():bar();
  HDC row=p.dc;
  if(hot&&d->style.material&&planeNew(&highlight,dc,p.w-2*cut,r->height)){
   row=highlight.dc;highlightY=y;bg=cobalt();fg=RGB(255,255,255);secondary=RGB(232,244,255);
   fill(row,(RECT){0,0,highlight.w,highlight.h},bg);SetViewportOrgEx(row,-cut,-y,NULL);
  }else if(hot)buttonSurface(p.dc,(RECT){D(6),y+1,p.w-D(6),y+r->height-1},8,bar(),bg);
  if(r->checked)mark(row,30,D(23),cy,17,hot?fg:accent(),bg);
  else if(ic>=0&&d->icons)mark(row,ic,D(23),cy,16,secondary,bg);
  int end=p.w-D(19);
  if(r->sub){mark(row,31,end-D(3),cy,16,secondary,bg);end-=D(23);}
  if(r->key){
   label(row,(RECT){D(38),y,end,y+r->height},r->text+r->key,statusFont,secondary,DT_RIGHT);
   end-=measure(p.dc,statusFont,r->text+r->key)+D(24);
  }
  label(row,(RECT){D(41),y,end,y+r->height},r->text,toolbarFont,fg,DT_LEFT);
 }
 if(d->extent>d->h){
  int ht=max(D(16),MulDiv(p.h,p.h,d->extent)),y=MulDiv(p.h-ht,d->scroll,d->extent-d->h);
  fill(p.dc,(RECT){p.w-D(4),y,p.w-2,y+ht},muted());
 }
 skin(&p,&d->style,(POINT){0},0,0,0,0,bar());
 if(highlight.bitmap){
  SetViewportOrgEx(highlight.dc,0,0,NULL);
  skin(&highlight,&d->style,(POINT){cut,highlightY},4,1,1,0,cobalt());
  BitBlt(p.dc,cut,highlightY,highlight.w,highlight.h,highlight.dc,0,0,SRCCOPY);planeFree(&highlight);
 }
 if(!d->style.blur)outline(p.dc,all,line());
 BitBlt(dc,0,0,p.w,p.h,p.dc,0,0,SRCCOPY);planeFree(&p);
}
static LRESULT CALLBACK dropProc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data){
 if(m==WM_ERASEBKGND)return 1;
 if(m==WM_PAINT){PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);drawDropdown((Dropdown*)data,dc);EndPaint(h,&ps);return 0;}
 return DefSubclassProc(h,m,w,l);
}
static void dropFree(Dropdown *d){
 if(d->hwnd)DestroyWindow(d->hwnd);
 free(d->rows);*d=(Dropdown){0};
}
static int dropNew(Dropdown *d,HWND owner,HMENU model,int x,int y,int align,Dropdown *parent){
 d->count=GetMenuItemCount(model);d->selected=-1;
 if(d->count<=0||d->count>4096)return 0;
 d->rows=calloc(d->count,sizeof(MenuRow));if(!d->rows)return 0;
 int t=D(6),widest=D(132),keyWidth=0,checked=-1;
 HDC dc=GetDC(owner);
 for(int i=0;i<d->count;i++){
  MenuRow *r=d->rows+i;
  MENUITEMINFOW mi={sizeof(mi)};mi.fMask=MIIM_STRING|MIIM_STATE|MIIM_FTYPE|MIIM_ID|MIIM_SUBMENU;
  mi.dwTypeData=r->text;mi.cch=ARRAYSIZE(r->text);
  GetMenuItemInfoW(model,i,TRUE,&mi);
  r->id=mi.wID;r->sub=mi.hSubMenu;r->disabled=!!(mi.fState&MFS_DISABLED);
  r->separator=!!(mi.fType&MFT_SEPARATOR);r->checked=!!(mi.fState&MFS_CHECKED);
  if(r->checked&&checked<0)checked=i;
  r->top=t;r->height=D(r->separator?9:33);t+=r->height;
  WCHAR *in=r->text,*out=in;
  while(*in){if(*in=='&'&&in[1]=='&')in++;*out++=*in++;}*out=0;
  WCHAR *split=wcschr(r->text,L'\t');
  if(split){*split=0;r->key=(int)(split+1-r->text);keyWidth=max(keyWidth,measure(dc,statusFont,split+1)+D(24));}
  widest=max(widest,measure(dc,toolbarFont,r->text)+(r->sub?D(22):0));
 }
 ReleaseDC(owner,dc);
 MONITORINFO info={sizeof(info)};GetMonitorInfoW(MonitorFromPoint((POINT){x,y},MONITOR_DEFAULTTONEAREST),&info);
 RECT area=info.rcWork;InflateRect(&area,-D(6),-D(6));
 d->w=min(min(area.right-area.left,D(460)),widest+keyWidth+D(62));
 d->extent=t+D(6);d->h=min(d->extent,area.bottom-area.top);
 if(d->extent>d->h&&checked>=0)chooseRow(d,checked);
 if(align)x-=d->w;
 if(parent&&x+d->w>area.right){RECT pr;GetWindowRect(parent->hwnd,&pr);x=pr.left-d->w;}
 if(!parent&&y+d->h>area.bottom&&y-d->h>=area.top)y-=d->h;
 x=max(area.left,min(area.right-d->w,x));y=max(area.top,min(area.bottom-d->h,y));
 d->hwnd=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,L"STATIC",L"QviqPad",WS_POPUP,
   x,y,d->w,d->h,owner,NULL,inst,NULL);
 if(!d->hwnd||!SetWindowSubclass(d->hwnd,dropProc,1,(DWORD_PTR)d)){dropFree(d);return 0;}
 d->style.height=d->h;d->icons=owner==win;promptMaterial(d->hwnd,&d->style);
 return 1;
}
static int trackChoices(HWND owner,HMENU model,int right,int x,int y){
 Dropdown root={0},child={0},*currentDrop=&root;
 if(useNativeUI()||!dropNew(&root,owner,model,x,y,right,NULL))
  return TrackPopupMenu(model,TPM_RETURNCMD|TPM_RIGHTBUTTON|(right?TPM_RIGHTALIGN:0),x,y,0,owner,NULL);
 ShowWindow(root.hwnd,SW_SHOWNOACTIVATE);UpdateWindow(root.hwnd);
 SetCapture(root.hwnd);
 int result=0;MSG m;
 while(GetCapture()==root.hwnd&&IsWindow(owner)){
  int rc=GetMessageW(&m,NULL,0,0);
  if(rc<=0){if(!rc)PostQuitMessage((int)m.wParam);break;}
  int open=0,key=0;
  if(m.message>=WM_MOUSEFIRST&&m.message<=WM_MOUSELAST){
   POINT pt=m.pt;
   int hit=child.hwnd?menuHit(&child,pt):-2;
   Dropdown *hitDrop=&child;
   if(hit==-2){hitDrop=&root;hit=menuHit(&root,pt);}
   if(m.message==WM_MOUSEWHEEL){
    if(hit==-2)continue;
    if(hitDrop==&root&&child.hwnd)dropFree(&child);
    currentDrop=hitDrop;
    hitDrop->scroll=max(0,min(hitDrop->extent-hitDrop->h,hitDrop->scroll+(GET_WHEEL_DELTA_WPARAM(m.wParam)>0?-1:1)*D(99)));
    hitDrop->selected=-1;InvalidateRect(hitDrop->hwnd,NULL,FALSE);continue;
   }
   int down=m.message==WM_LBUTTONDOWN||m.message==WM_RBUTTONDOWN;
   int up=m.message==WM_LBUTTONUP||m.message==WM_RBUTTONUP;
   if(hit==-2){if(down)break;continue;}
   if(hitDrop==&root&&child.hwnd&&hit!=root.selected&&hit>=0)dropFree(&child);
   currentDrop=hitDrop;
   if(hit<0){if(!child.hwnd)chooseRow(hitDrop,-1);continue;}
   ScreenToClient(hitDrop->hwnd,&pt);
   if(hitDrop->style.material&&abs(pt.x-hitDrop->style.light.x)+abs(pt.y-hitDrop->style.light.y)>D(3)){
    hitDrop->style.light=pt;InvalidateRect(hitDrop->hwnd,NULL,FALSE);
   }
   chooseRow(hitDrop,hit);
   if(hitDrop==&root&&root.rows[hit].sub)open=1;
   else if(up){result=hitDrop->rows[hit].id;break;}
  }else if(m.message==WM_KEYDOWN||m.message==WM_SYSKEYDOWN){
   key=(int)m.wParam;
   if(key==VK_ESCAPE||key==VK_LEFT){
    if(!child.hwnd)break;
    dropFree(&child);currentDrop=&root;continue;
   }
   if(key==VK_F10||key==VK_MENU||key==VK_TAB)break;
   if(child.hwnd&&currentDrop==&root&&key!=VK_RIGHT)dropFree(&child);
   if(key==VK_HOME||key==VK_END)currentDrop->selected=-1;
   if(key==VK_UP||key==VK_DOWN||key==VK_HOME||key==VK_END){
    stepRow(currentDrop,key==VK_UP||key==VK_END?-1:1);continue;
   }
   if(key==VK_RETURN||key==VK_RIGHT||key==VK_SPACE){
    if(currentDrop->selected<0)stepRow(currentDrop,1);
    if(currentDrop->selected<0)continue;
    MenuRow *r=&currentDrop->rows[currentDrop->selected];
    if(r->sub)open=1;
    else if(key!=VK_RIGHT){result=r->id;break;}
   }
  }else{
   if(m.message==WM_CANCELMODE||m.message==WM_CLOSE||m.message==FIRE){
    PostMessageW(m.hwnd,m.message,m.wParam,m.lParam);break;
   }
   TranslateMessage(&m);DispatchMessageW(&m);
   if(!GetActiveWindow())break;
   continue;
  }
  if(open){
   RECT bounds;GetWindowRect(root.hwnd,&bounds);
   MenuRow *r=root.rows+root.selected;
   if(!child.hwnd&&dropNew(&child,owner,r->sub,bounds.right,bounds.top+r->top-root.scroll-D(6),0,&root))
    ShowWindow(child.hwnd,SW_SHOWNOACTIVATE);
   if(child.hwnd&&key){currentDrop=&child;stepRow(&child,1);}
  }
 }
 if(GetCapture()==root.hwnd)ReleaseCapture();
 dropFree(&child);dropFree(&root);
 return result;
}
