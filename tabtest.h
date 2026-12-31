// QA only. Paint this program's own client area to a bitmap, without screen capture.
static void drawControl(HDC dc,HWND h){
 if(!(GetWindowLongW(h,GWL_STYLE)&WS_VISIBLE))return;
 DRAWITEMSTRUCT di={0};di.CtlID=GetDlgCtrlID(h);di.hDC=dc;di.hwndItem=h;
 RECT rect;GetWindowRect(h,&rect);MapWindowPoints(HWND_DESKTOP,win,(POINT*)&rect,2);GetClientRect(h,&di.rcItem);
 int token=SaveDC(dc);SetViewportOrgEx(dc,rect.left,rect.top,NULL);
 IntersectClipRect(dc,0,0,di.rcItem.right,di.rcItem.bottom);drawButton(&di);RestoreDC(dc,token);
}
static void snapshot(const char *name,int width,int height){
 RECT rc={0,0,width,height};AdjustWindowRectEx(&rc,WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,FALSE,WS_EX_ACCEPTFILES);
 SetWindowPos(win,NULL,0,0,rc.right-rc.left,rc.bottom-rc.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
 layout();GetClientRect(win,&rc);width=rc.right;height=rc.bottom;
 HDC dc=CreateCompatibleDC(NULL);DWORD *bits=NULL;BITMAPINFO info={0};
 info.bmiHeader=(BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER),width,-height,1,32,BI_RGB};
 HBITMAP img=CreateDIBSection(dc,&info,DIB_RGB_COLORS,(void**)&bits,NULL,0);
 HGDIOBJ old=SelectObject(dc,img);
 render(dc,rc,rc);
 Plane surface={dc,img,old,bits,width,height};
 if(glassVisible)glassBars(&surface,0,0,height);
 for(int i=0;i<buttonCount;i++)drawControl(dc,buttons[i]);
 for(int i=0;i<total;i++)if(sheets[i]->width){drawControl(dc,sheets[i]->tab);drawControl(dc,sheets[i]->close);}
 RECT pos;GetWindowRect(edit,&pos);MapWindowPoints(NULL,win,(POINT*)&pos,2);
 int saved=SaveDC(dc);SetViewportOrgEx(dc,pos.left,pos.top,NULL);
 IntersectClipRect(dc,0,0,pos.right-pos.left,pos.bottom-pos.top);
 send(WM_PRINTCLIENT,dc,PRF_CLIENT|PRF_ERASEBKGND);RestoreDC(dc,saved);
 GdiFlush();
 // WM_PRINTCLIENT omits DWM. Composite against a plain themed backing for review.
 if(glassVisible&&acrylic)for(int y=0;y<height;y++){
  if(y>=frameHeight&&y<height-D(36))continue;
  for(int x=0;x<width;x++){
   DWORD *v=&bits[y*width+x];
   int a=255-(*v>>24);
   *v+=RGB(a*GetBValue(bar())/255,a*GetGValue(bar())/255,a*GetRValue(bar())/255);
  }
 }
 FILE *f=fopen(name,"wb");BITMAPFILEHEADER h={0x4d42,54+width*height*4,0,0,54};
 fwrite(&h,14,1,f);fwrite(&info.bmiHeader,40,1,f);fwrite(bits,4,width*height,f);fclose(f);
 SelectObject(dc,old);DeleteObject(img);DeleteDC(dc);
}
static void qcheck(int ok,int error){if(!ok)ExitProcess(error);}
static const char *reviewFile;
static int reviewMode;
void reviewPrompt(HWND dlg,Prompt *s){
 RECT rc;GetClientRect(dlg,&rc);
 Plane p;int w=rc.right,h=rc.bottom;
 qcheck(planeNew(&p,NULL,w,h),180);
 promptBackground(dlg,s,p.dc);
 qcheck(s->material==glassVisible&&GetDlgItem(dlg,IDYES)!=NULL,181);
 for(HWND b=GetWindow(dlg,GW_CHILD);b;b=GetWindow(b,GW_HWNDNEXT)){
  DRAWITEMSTRUCT di={0};di.CtlID=GetDlgCtrlID(b);di.hDC=p.dc;di.hwndItem=b;
  POINT pt={0};MapWindowPoints(b,dlg,&pt,1);GetClientRect(b,&di.rcItem);
  qcheck(pt.x>=0&&pt.y>=0&&pt.x+di.rcItem.right<=w&&pt.y+di.rcItem.bottom<=h,182);
  SetViewportOrgEx(p.dc,pt.x,pt.y,NULL);promptButton(dlg,s,&di);
 }
 GdiFlush();
 if(s->blur)for(int i=0;i<w*h;i++){
  int a=255-(p.bits[i]>>24);
  p.bits[i]+=RGB(a*GetBValue(bar())/255,a*GetGValue(bar())/255,a*GetRValue(bar())/255);
 }
 FILE *f=fopen(reviewFile,"wb");BITMAPFILEHEADER fh={0x4d42,54+w*h*4,0,0,54};
 BITMAPINFOHEADER bh={sizeof(bh),w,-h,1,32,BI_RGB};
 fwrite(&fh,14,1,f);fwrite(&bh,40,1,f);fwrite(p.bits,4,w*h,f);fclose(f);
 planeFree(&p);
 switch(reviewMode){
  case 0:SendMessageW(dlg,WM_CLOSE,0,0);break;
  case 1:SendMessageW(GetDlgItem(dlg,PROMPT_X),BM_CLICK,0,0);break;
  case 2:SendMessageW(GetDlgItem(dlg,IDYES),WM_KEYDOWN,VK_RETURN,0);break;
  case 3:SendMessageW(GetDlgItem(dlg,100),BM_CLICK,0,0);break;
  case 4:{MSG esc={GetDlgItem(dlg,IDYES),WM_KEYDOWN,VK_ESCAPE,0};IsDialogMessageW(dlg,&esc);break;}
  case 5:SendMessageW(GetDlgItem(dlg,IDNO),BM_CLICK,0,0);break;
 }
}
static void previewPrompts(void){
 const char *files[]={"prompt-light.bmp","prompt-dark.bmp","prompt-glass-light.bmp","prompt-glass-dark.bmp","prompt-tab.bmp","prompt-long.bmp"};
 int expected[]={IDCANCEL,IDCANCEL,IDYES,100,IDCANCEL,IDNO};
 for(int i=0;i<6;i++){
  reviewMode=i;reviewFile=files[i];dark=i%2;glass=i>=2;syncGlass(1);
  wcscpy_s(page->name,340,i==4?L"Без имени 1":L"Default.txt");
  wcscpy_s(path,N,i==4?L"":i==5?L"X:\\Документы\\Очень длинная папка для тестирования\\Материалы по проекту\\Черновики\\Архив\\Default.txt":L"X:\\Default.txt");
  qcheck(runPrompt(i!=4)==expected[i],184+i);
 }
 glass=0;syncGlass(1);
}
static void proof(Plane *p,const char *file,int blur){
 GdiFlush();
 int w=p->w,h=p->h;
 if(blur)for(int i=0;i<w*h;i++){
  int a=255-(p->bits[i]>>24);p->bits[i]+=RGB(a*GetBValue(bar())/255,a*GetGValue(bar())/255,a*GetRValue(bar())/255);
 }
 FILE *f=fopen(file,"wb");qcheck(f!=NULL,196);
 BITMAPFILEHEADER fh={0x4d42,54+w*h*4,0,0,54};
 BITMAPINFOHEADER bh={sizeof(bh),w,-h,1,32,BI_RGB};
 fwrite(&fh,14,1,f);fwrite(&bh,40,1,f);fwrite(p->bits,4,w*h,f);fclose(f);
 planeFree(p);
}
static void menuProof(HMENU model,int idx,const char *file){
 Dropdown d={0};qcheck(dropNew(&d,win,model,10,10,0,NULL),190);
 chooseRow(&d,idx);
 POINT pt={D(34),d.rows[idx].top-d.scroll+D(10)};
 ClientToScreen(d.hwnd,&pt);qcheck(menuHit(&d,pt)==idx,210);
 d.style.light=(POINT){D(72),d.rows[idx].top-d.scroll+D(8)};
 Plane p;qcheck(planeNew(&p,NULL,d.w,d.h),191);drawDropdown(&d,p.dc);
 proof(&p,file,d.style.blur);dropFree(&d);
}
static int panelStep;
void reviewPanel(Panel *s){
 const char *names[]={"panel-notice.bmp","panel-find.bmp","panel-replace.bmp","panel-font.bmp","panel-open.bmp","panel-save.bmp","panel-print.bmp"};
 HWND dlg=s->dlg;RECT r;GetClientRect(dlg,&r);
 qcheck(s->style.material==glassVisible,192);
 Plane p;qcheck(planeNew(&p,NULL,r.right,r.bottom),193);
 panelBackground(s,p.dc);
 for(HWND b=GetWindow(dlg,GW_CHILD);b;b=GetWindow(b,GW_HWNDNEXT)){
  DRAWITEMSTRUCT di={0};di.CtlID=GetDlgCtrlID(b);di.hDC=p.dc;di.hwndItem=b;
  POINT pt={0};MapWindowPoints(b,dlg,&pt,1);GetClientRect(b,&di.rcItem);
  qcheck(pt.x>=0&&pt.y>=0&&pt.x+di.rcItem.right<=p.w&&pt.y+di.rcItem.bottom<=p.h,194);
  int saved=SaveDC(p.dc);SetViewportOrgEx(p.dc,pt.x,pt.y,NULL);
  if(di.CtlID==INPUT1||di.CtlID==INPUT2||di.CtlID==LISTING){
   IntersectClipRect(p.dc,0,0,di.rcItem.right,di.rcItem.bottom);
   SendMessageW(b,WM_PRINTCLIENT,(WPARAM)p.dc,PRF_CLIENT|PRF_ERASEBKGND);GdiFlush();
   for(int j=0;j<di.rcItem.bottom;j++)for(int i=0;i<di.rcItem.right;i++)p.bits[(j+pt.y)*p.w+i+pt.x]|=0xff000000;
  }else panelButton(s,&di);
  RestoreDC(p.dc,saved);
 }
 if(!panelStep)proof(&p,names[s->kind],s->style.blur);else planeFree(&p);
 if(isSearch(s))return;
 if(s->kind==PRINT_PANEL){SendMessageW(dlg,WM_CLOSE,0,0);return;}
 if(s->kind==NOTICE){SendMessageW(dlg,WM_COMMAND,IDNO,0);return;}
 if(s->kind==FONT_PANEL){SendMessageW(dlg,WM_COMMAND,PRIMARY,0);return;}
 if(s->kind==OPEN_PANEL){
  HWND list=item(s,LISTING);
  if(panelStep==1){
   SendMessageW(list,LB_SETSEL,TRUE,SendMessageW(list,LB_FINDSTRINGEXACT,-1,(LPARAM)L"main.py"));
   SendMessageW(list,LB_SETSEL,TRUE,SendMessageW(list,LB_FINDSTRINGEXACT,-1,(LPARAM)L"notes.txt"));
  }else SetDlgItemTextW(dlg,INPUT2,L"main.py");
 }else SetDlgItemTextW(dlg,INPUT2,panelStep?L"notes.txt":L"новый");
 SendMessageW(dlg,WM_COMMAND,PRIMARY,0);
 if(panelStep&&s->kind==SAVE_PANEL)SendMessageW(dlg,WM_CLOSE,0,0);
}
static void previewPanels(void){
 dark=1;glass=1;syncGlass(1);
 PostMessageW(win,WM_KEYDOWN,VK_HOME,0);PostMessageW(win,WM_KEYDOWN,VK_DOWN,0);
 PostMessageW(win,WM_KEYDOWN,VK_RETURN,0);
 qcheck(trackChoices(win,menu[0],0,10,10)==2,207);
 PostMessageW(win,WM_KEYDOWN,VK_HOME,0);
 for(int i=0;i<4;i++)PostMessageW(win,WM_KEYDOWN,VK_DOWN,0);
 PostMessageW(win,WM_KEYDOWN,VK_RIGHT,0);PostMessageW(win,WM_KEYDOWN,VK_HOME,0);
 PostMessageW(win,WM_KEYDOWN,VK_DOWN,0);PostMessageW(win,WM_KEYDOWN,VK_DOWN,0);
 PostMessageW(win,WM_KEYDOWN,VK_RETURN,0);
 qcheck(trackChoices(win,menu[3],0,10,10)==3002,208);
 PostMessageW(win,WM_KEYDOWN,VK_ESCAPE,0);
 qcheck(!trackChoices(win,options,1,10,10),209);
 CheckMenuItem(options,53,MF_CHECKED);CheckMenuItem(options,31,MF_CHECKED);
 CheckMenuItem(options,30,MF_CHECKED);CheckMenuItem(options,36,MF_CHECKED);
 menuProof(menu[0],2,"menu-file.bmp");menuProof(options,4,"menu-options.bmp");
 menuProof(menu[1],4,"menu-edit.bmp");menuProof(menu[2],2,"menu-search.bmp");
 CheckMenuRadioItem(menu[4],40,44,40,MF_BYCOMMAND);CheckMenuRadioItem(menu[4],50,52,51,MF_BYCOMMAND);
 menuProof(menu[4],6,"menu-format.bmp");
 wcscpy_s(findbuf,1024,L"print");wcscpy_s(repl,1024,L"вывести");
 showSearch(1);qcheck(IsWindow(searchBox),195);
 glass=0;dark=0;syncGlass(1);refreshSearch();
 qcheck(!searchState.style.material&&!searchState.style.blur,205);
 glass=1;dark=1;syncGlass(1);refreshSearch();
 qcheck(searchState.style.material==glassVisible,206);
 SendMessageW(item(&searchState,MATCH_CASE),BM_CLICK,0,0);
 SendMessageW(item(&searchState,NEXT),BM_CLICK,0,0);
 MSG m;qcheck(PeekMessageW(&m,win,FIRE,FIRE,PM_REMOVE)&&m.wParam==24&&(fr.Flags&FR_MATCHCASE),196);
 SendMessageW(searchBox,WM_CLOSE,0,0);
 LOGFONTW face=lf;qcheck(pickFace(&face)==IDOK,197);
 *path=0;GetFullPathNameW(L"Samples",N,lastFolder,NULL);
 qcheck(pickFile(0)==IDOK&&wcsstr(candidate,L"main.py"),198);
 dark=0;glass=0;syncGlass(1);
 CheckMenuItem(menu[3],36,MF_CHECKED);CheckMenuItem(menu[3],30,MF_CHECKED);menuProof(menu[3],4,"menu-view.bmp");
 CheckMenuRadioItem(langMenu,3000,3020,3002,MF_BYCOMMAND);menuProof(langMenu,3,"menu-lang.bmp");
 showSearch(0);qcheck(IsWindow(searchBox),199);SendMessageW(searchBox,WM_CLOSE,0,0);
 qcheck(pickFile(1)==IDOK&&wcsstr(candidate,L"новый.txt"),200);
 PRINTDLGW pd={0};int count=0;qcheck(pickPrinter(&pd,&count)==IDCANCEL,201);
 qcheck(notice(win,L"Файл на диске изменён или удалён. Перезаписать его текущим текстом?",308)==IDNO,202);
 panelStep=1;
 qcheck(pickFile(1)==IDCANCEL,203);
 qcheck(pickFile(0)==IDOK&&pendingCount==1,204);nextFile();
 *candidate=0;
}
static void sample(const WCHAR *file,const WCHAR *text){
 qcheck(bp_set((const char*)text,(wcslen(text)+1)*2),71);wcscpy_s(path,N,file);dirty=-1;syncTitle();
}
static void preview(void){
 dark=0;wrap=1;numbers=1;zoom=100;
 sample(L"Заметки.txt",L"Список задач");
 bp_tab(1,0);
 sample(L"План поездки.md",L"ВЫХОДНЫЕ В КАРЕЛИИ\r\rСуббота, 12 июня\r09:30   Встречаемся на вокзале\r11:00   Прогулка по набережной\r14:00   Обед в старом городе\r\rВоскресенье, 13 июня\r08:15   Поезд до Сортавалы\r10:00   Горный парк «Рускеала»\r\rВзять с собой\r— Дождевик и запасные носки\r— Термос, чай и бутерброды\r— Зарядку для телефона");
 send(EM_SETSEL,61,61);send(WM_VSCROLL,SB_TOP,0);
 bp_tab(1,0);sample(L"маршрут.py",L"print(42)");send(EM_SETSEL,0,0);send(EM_REPLACESEL,TRUE,L"# ");
 bp_tab(0,1);syncTitle();
 send(WM_VSCROLL,SB_TOP,0);snapshot("light.bmp",1140,663);
 dark=1;revision++;theme();snapshot("dark.bmp",1140,663);
 send(EM_SETSEL,0,0);send(EM_REPLACESEL,TRUE,L" ");
 syncTitle();snapshot("narrow.bmp",510,504);
 for(int i=0;i<10;i++)bp_tab(1,0);
 snapshot("overflow.bmp",730,340);
}
static int colorAt(int p){
 ITextDocument *doc=model();ITextRange *r=NULL;ITextFont *font=NULL;long color=-1;
 ITextDocument_Range(doc,p,p+1,&r);ITextRange_GetFont(r,&font);ITextFont_GetForeColor(font,&color);
 ITextFont_Release(font);ITextRange_Release(r);ITextDocument_Release(doc);return color;
}
static int codePreview(void){
 static int step=0;
 static const WCHAR code[]=L"from pathlib import Path\rfrom collections import Counter\r\r\rdef top_words(file: Path, limit: int = 5) -> list:\r    \"\"\"Вернуть самые частые слова в файле.\"\"\"\r    text = file.read_text(encoding=\"utf-8\")\r    words = text.casefold().split()\r    return Counter(words).most_common(limit)\r\r\rif __name__ == \"__main__\":\r    # Частота слов в заметках\r    notes = Path(\"заметки.txt\")\r    for word, count in top_words(notes, limit=10):\r        print(f\"{word} — {count}\")\r";
 switch(step++){
 case 0:
  glass=0;dark=0;wrap=1;numbers=1;zoom=100;ending=1;
  sample(L"заметки.txt",L"текст");bp_tab(1,0);sample(L"config.json",L"{}");
  bp_tab(1,0);sample(L"частоты.py",code);send(EM_SETSEL,46,46);
  return 90;
 case 1:{
  snapshot("python-light.bmp",1120,632);
  qcheck(buttonCount==13&&GetMenuState(options,53,MF_BYCOMMAND)!=-1,168);
  glass=1;syncGlass(1);
  snapshot("glass-light.bmp",1120,632);
  snapshot("glass-compact.bmp",510,504);
  glass=0;syncGlass(1);
  qcheck(page->language==2,150);
  qcheck(colorAt(0)==tokenColor(1),151);
  qcheck(colorAt((int)(wcsstr(code,L"# ")-code))==tokenColor(4),152);
  qcheck(!send(EM_GETMODIFY,0,0),153);
  qcheck(!send(EM_CANUNDO,0,0),154);
  CHARRANGE r;send(EM_EXGETSEL,0,&r);qcheck(r.cpMin==46&&r.cpMax==46,155);
  dark=1;revision++;theme();return 90;
 }
 case 2:
  snapshot("python-dark.bmp",1120,632);
  glass=1;syncGlass(1);snapshot("glass-dark.bmp",1120,632);
  glass=0;syncGlass(1);
  qcheck(colorAt(0)==tokenColor(1)&&!send(EM_GETMODIFY,0,0),156);
  send(EM_SETSEL,0,0);send(EM_REPLACESEL,TRUE,L"# ");return 90;
 case 3:
  qcheck(colorAt(2)==tokenColor(4)&&send(EM_GETMODIFY,0,0),157);
  qcheck(send(EM_UNDO,0,0),158);return 90;
 case 4:
  qcheck(length()==wcslen(code)&&colorAt(0)==tokenColor(1),159);
  qcheck(send(EM_REDO,0,0),160);return 90;
 case 5:
  qcheck(length()==wcslen(code)+2&&colorAt(0)==tokenColor(4),161);
  bp_action(3001);return 90;
 case 6:
  qcheck(colorAt(0)==ink(),162);bp_action(3000);return 90;
 case 7:
  qcheck(colorAt(0)==tokenColor(4),163);
  {
   const WCHAR row[]=L"def hello(x): return x + 10  # text\r";
   int n=ARRAYSIZE(row)-1;WCHAR *many=calloc(4000*n+1,sizeof(WCHAR));
   for(int i=0;i<4000;i++)memcpy(many+i*n,row,n*2);
   sample(L"large.PYI",many);free(many);
   send(EM_SETSEL,-1,-1);send(EM_SCROLLCARET,0,0);return 90;
  }
 case 8:
  qcheck(language()==2&&page->offset>0&&colorAt(length()-3)==tokenColor(4),164);
  send(EM_SETSEL,0,0);send(EM_SCROLLCARET,0,0);return 90;
 case 9:
  qcheck(page->offset==0&&colorAt(0)==tokenColor(1),165);
  qcheck(!send(EM_GETMODIFY,0,0),166);
  previewPrompts();previewPanels();preview();return -1;
 }
 return -1;
}
static int glassTest(int restore){
 static int step=0;
 if(step++==0){
  qcheck(glass==restore,170);
  qcheck(GetMenuState(menu[3],53,MF_BYCOMMAND)!=-1,171);
  send(EM_REPLACESEL,TRUE,L"QviqPad");send(EM_SETSEL,2,6);
  return 53;
 }
 qcheck(glass==!restore,172);
 CHARRANGE r;send(EM_EXGETSEL,0,&r);
 qcheck(r.cpMin==2&&r.cpMax==6&&length()==7&&send(EM_CANUNDO,0,0),173);
 if(!restore){
  enum DWM_SYSTEMBACKDROP_TYPE mode=DWMSBT_AUTO;
  HRESULT hr=DwmGetWindowAttribute(win,DWMWA_SYSTEMBACKDROP_TYPE,&mode,sizeof(mode));
  FILE *f=fopen("backdrop-check.txt","w");
  fprintf(f,"Glass %d | Acrylic %d | DWM hr %lx type %d\n",glassVisible,acrylic,hr,mode);
  fclose(f);
  if(acrylic&&SUCCEEDED(hr))qcheck(mode==DWMSBT_TRANSIENTWINDOW,174);
  SendMessageW(buttons[12],WM_MOUSEMOVE,0,MAKELPARAM(16,16));
  qcheck(hot==212,175);
  SendMessageW(buttons[12],WM_MOUSELEAVE,0,0);qcheck(hot==-1,176);
 }else qcheck(!acrylic&&!glassVisible,177);
 return -1;
}
static int scenario(void){
 static int step=0;
 switch(step++){
 case 0:qcheck(total==1&&active==0,70);
  send(EM_REPLACESEL,TRUE,L"первый");send(EM_STOPGROUPTYPING,0,0);send(EM_REPLACESEL,TRUE,L"+");syncTitle();return 41;
 case 1:qcheck(encoding==1&&page->changed,72);return 1;
 case 2:qcheck(total==2&&active==1&&length()==0&&encoding==0,73);
  send(EM_REPLACESEL,TRUE,L"вкладка 2");syncTitle();return 1;
 case 3:qcheck(active==2&&total==3,74);return 38;
 case 4:qcheck(length()==9&&active==1,75);return 1000;
 case 5:qcheck(length()==7&&active==0&&encoding==1&&send(EM_CANUNDO,0,0),76);return 10;
 case 6:qcheck(length()==6,77);return 2002;
 case 7:qcheck(total==2&&active==0&&length()==6,78);return 7;
 case 8:qcheck(total==2&&active==1&&length()==9&&answers==2,79);return 9;
 case 9:qcheck(total==1&&active==0&&length()==6,80);return 1;
 case 10:wcscpy_s(candidate,N,L"первая.txt");return 8;
 case 11:qcheck(total==2&&length()==3&&*path,81);return 1000;
 case 12:wcscpy_s(candidate,N,L"первая.txt");return 8;
 case 13:qcheck(total==2&&active==1,82);return 2000;
 case 14:qcheck(total==1&&length()==3,83);{
   WCHAR dir[N];GetCurrentDirectoryW(N,dir);
   WCHAR selection[N];int k=swprintf_s(selection,N,L"%s",dir)+1;
   const WCHAR names[]=L"первая.txt\0вторая.py\0третья.md\0";
   memcpy(selection+k,names,sizeof(names));
   qcheck(collectFiles(selection)&&pendingCount==2,85);return 8;
  }
 case 15:qcheck(total==2&&length()==3,86);return nextFile();
 case 16:qcheck(total==3&&length()==4,87);return nextFile();
 case 17:qcheck(total==4&&length()==5&&pendingCount==0,88);return 38;
 case 18:qcheck(active==2&&length()==4,89);return 7;
 default:ExitProcess(84);
 }
 return -1;
}

