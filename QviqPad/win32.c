#define COBJMACROS
#include <math.h>
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#define _RICHEDIT_VER 0x0800
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <wincrypt.h>
#include <dpapi.h>
#include <winsqlite/winsqlite3.h>
#include <commdlg.h>
#include <winspool.h>
#include <cderr.h>
#include <commctrl.h>
#include <richedit.h>
#include <dwmapi.h>

#include <ole2.h>
#include <tom.h>
#include "icons.h"
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <wchar.h>
#include <string.h>

#define N 32768
#define MAXCHARS 33554432
#define USE_SYSTEM 900
#define send(m,w,l) SendMessageW(edit,m,(WPARAM)(w),(LPARAM)(l))
#define FIRE (WM_APP+42)
static HINSTANCE inst;
static HWND win,edit,searchBox,tool;
#define MAXT 128
typedef struct {
 HWND view,tab,close;
 HFONT face;
 WIN32_FILE_ATTRIBUTE_DATA last;
 WCHAR file[N],name[340];
 int changed,serial,revision,scaled,origin,width,discardOnExit;
 int mode,language,relex,offset,start,end;
 BYTE *styles;
 int styleCount,charset,lineMode,needsWrite,storedAt,metaOK;
} Sheet;
static Sheet *sheets[MAXT];
static int total,active,serial,revision=1,numbers=1,first,topInset,gutter,compact,hot=-1;
#define page (sheets[active])
#define path (page->file)
#define stamp (page->last)
#define body (page->face)
static WCHAR candidate[N],title[N+100],findbuf[1024],repl[1024];
static HANDLE input;
static int dpi=96,wrap=1,dark=0,zoom=100,encoding,ending,extra,dirty=-1,shown;
static LOGFONTW lf;
static HFONT ui,statusFont,strong,digits,toolbarFont,saveFont;
static HMENU menu[5];
static HWND buttons[13];
static int current=-1,buttonCount;
static const int actions[]={1,3,20,30,31,4};
static const WCHAR *tips[]={L"Новая вкладка  (Ctrl+N)",L"Открыть  (Ctrl+O)",L"Найти  (Ctrl+F)",L"Перенос по словам  (Alt+Z)",L"Сменить тему",L"Сохранить  (Ctrl+S)",L"Список вкладок",L"Настройки  (Ctrl+,)"};
static FINDREPLACEW fr;
static UINT findmsg;
static int restoring=1,sessionError,autosavePending,newWindow,requestedSlot;
static void scheduleDraft(void);
static int checkpoint(int mode);
static WCHAR *pending[MAXT];
static int pendingCount;
static int queueFile(const WCHAR *file){
 if(!file||!*file||pendingCount>=MAXT)return 0;
 WCHAR *copy=_wcsdup(file);if(!copy)return 0;
 pending[pendingCount++]=copy;return 1;
}
static int nextFile(void){
 wcscpy_s(candidate,N,pending[0]);free(pending[0]);
 pendingCount--;memmove(pending,pending+1,pendingCount*sizeof(*pending));
 return 8;
}
static int sameBuild(HWND other){
 DWORD pid=0;GetWindowThreadProcessId(other,&pid);
 if(!pid||pid==GetCurrentProcessId())return 0;
 HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
 if(!p)return 0;
 WCHAR own[N],target[N];DWORD count=N;
 int equal=GetModuleFileNameW(NULL,own,N)&&QueryFullProcessImageNameW(p,0,target,&count)&&!_wcsicmp(own,target);
 CloseHandle(p);return equal;
}

static int D(int x){return MulDiv(x,dpi,96);}
static DWORD paper(void){return dark?RGB(15,23,42):RGB(255,255,255);}
static DWORD bar(void){return dark?RGB(24,35,55):RGB(248,250,254);}
static DWORD rail(void){return dark?RGB(52,85,121):RGB(224,235,250);}
static DWORD line(void){return dark?RGB(52,68,94):RGB(215,224,239);}
static DWORD ink(void){return dark?RGB(239,245,255):RGB(25,39,66);}
static DWORD muted(void){return dark?RGB(171,190,217):RGB(73,93,124);}
static DWORD accent(void){return dark?RGB(140,193,255):RGB(27,77,193);}
static DWORD tint(void){return dark?RGB(35,63,110):RGB(221,235,255);}
static DWORD cobalt(void){return dark?RGB(34,94,211):RGB(31,87,211);}
static void fill(HDC dc,RECT r,COLORREF c){SetDCBrushColor(dc,c); FillRect(dc,&r,GetStockObject(DC_BRUSH));}
static void pill(HDC dc,RECT r,int radius,DWORD c){
 HGDIOBJ b=SelectObject(dc,GetStockObject(DC_BRUSH)),p=SelectObject(dc,GetStockObject(NULL_PEN));
 SetDCBrushColor(dc,c);RoundRect(dc,r.left,r.top,r.right+1,r.bottom+1,D(radius*2),D(radius*2));
 SelectObject(dc,b);SelectObject(dc,p);
}
static DWORD blend(DWORD a,DWORD b,int t);
#include "glass.h"
static void buttonSurface(HDC dc,RECT r,int radius,COLORREF bg,COLORREF fg){
 int rad=min(D(radius),min((r.right-r.left)/2,(r.bottom-r.top)/2));
 fill(dc,(RECT){r.left+rad,r.top,r.right-rad,r.bottom},fg);
 fill(dc,(RECT){r.left,r.top+rad,r.left+rad,r.bottom-rad},fg);
 fill(dc,(RECT){r.right-rad,r.top+rad,r.right,r.bottom-rad},fg);
 for(int y=0;y<rad;y++)for(int x=0;x<rad;x++){
  double dx=rad-x-.5,dy=rad-y-.5;
  double coverage=rad+.5-sqrt(dx*dx+dy*dy);
  if(coverage<=0)continue;
  DWORD edge=coverage>=1?fg:blend(bg,fg,(int)(coverage*255+.5));
  SetPixelV(dc,r.left+x,r.top+y,edge);SetPixelV(dc,r.right-1-x,r.top+y,edge);
  SetPixelV(dc,r.left+x,r.bottom-1-y,edge);SetPixelV(dc,r.right-1-x,r.bottom-1-y,edge);
 }
}
static void mark(HDC dc,int id,int cx,int cy,int size,COLORREF fg,COLORREF bg){
 DWORD out[96*96];int w=min(96,D(size));
 for(int y=0;y<w;y++)for(int x=0;x<w;x++){
  // Exact area filter for fractional Windows display scaling.
  int a=0,x0=x*96,y0=y*96,x1=x0+96,y1=y0+96;
  for(int j=y0/w;j*w<y1;j++){
   int height=min(y1,(j+1)*w)-max(y0,j*w);
   for(int i=x0/w;i*w<x1;i++)
    a+=marks[id][j*96+i]*height*(min(x1,(i+1)*w)-max(x0,i*w));
  }
  a=(a+4608)/9216;
  int red=(GetRValue(fg)*a+GetRValue(bg)*(255-a))/255;
  int green=(GetGValue(fg)*a+GetGValue(bg)*(255-a))/255;
  int blue=(GetBValue(fg)*a+GetBValue(bg)*(255-a))/255;
  out[y*w+x]=RGB(blue,green,red);
 }
 BITMAPINFO bm={0};bm.bmiHeader=(BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER),w,-w,1,32,BI_RGB};
 SetDIBitsToDevice(dc,cx-w/2,cy-w/2,w,w,0,0,0,w,out,&bm,DIB_RGB_COLORS);
}
static void stroke(HDC dc,int x,int y,int a,int b,COLORREF c){
 HPEN pen=CreatePen(PS_SOLID,max(1,D(1)),c);HGDIOBJ old=SelectObject(dc,pen);
 MoveToEx(dc,x,y,NULL);LineTo(dc,a,b);SelectObject(dc,old);DeleteObject(pen);
}
static void label(HDC dc, RECT r,const WCHAR *text, HFONT font, DWORD color, UINT align){
 HFONT old=SelectObject(dc,font); SetBkMode(dc,TRANSPARENT); SetTextColor(dc,color);
 DrawTextW(dc,text,-1,&r,align|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS);
 SelectObject(dc,old);
}
static void utf(WCHAR *dst,int cap,const char *s,size_t n){
 int k=MultiByteToWideChar(CP_UTF8,0,s,(int)n,dst,cap-1);dst[k]=0;
}
static int notice(HWND parent,const WCHAR *text,UINT flags);
static int pickFile(int save);
static void refreshSearch(void);
int bp_ask(int flags,const char *s,size_t len){
 WCHAR msg[2048];utf(msg,2048,s,len);return notice(IsWindow(searchBox)&&GetActiveWindow()==searchBox?searchBox:win,msg,flags);
}
#include "prompt.h"
int bp_leave(int allowDraft){
 WCHAR question[448];
 swprintf_s(question,ARRAYSIZE(question),L"Сохранить изменения в «%s»?",page->name);
 RedrawWindow(win,NULL,NULL,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);
 HIGHCONTRASTW hc={sizeof(hc)};
 SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0);
 if(!(hc.dwFlags&HCF_HIGHCONTRASTON)){
  int result=runPrompt(allowDraft);
  if(result!=-1)return result;
 }
 TASKDIALOG_BUTTON buttonsList[3];
 int n=0;
 buttonsList[n++]=(TASKDIALOG_BUTTON){IDYES,*path?L"Сохранить\nЗаписать изменения в файл.":L"Сохранить\nВыбрать имя и папку для нового файла."};
 if(allowDraft)buttonsList[n++]=(TASKDIALOG_BUTTON){100,L"Оставить черновик\nВосстановить вкладку при следующем запуске. Файл на диске не изменится."};
 buttonsList[n++]=(TASKDIALOG_BUTTON){IDNO,L"Не сохранять\nЗакрыть вкладку и удалить её несохранённые изменения."};
 TASKDIALOGCONFIG cfg={0};
 cfg.cbSize=sizeof(cfg);cfg.hwndParent=win;cfg.pszWindowTitle=L"QviqPad";
 cfg.dwFlags=TDF_ALLOW_DIALOG_CANCELLATION|TDF_USE_COMMAND_LINKS|TDF_POSITION_RELATIVE_TO_WINDOW;
 cfg.pszMainInstruction=question;cfg.pszMainIcon=TD_WARNING_ICON;
 cfg.pszContent=*path?path:L"Этот документ ещё не сохранён в файл.";
 cfg.dwCommonButtons=TDCBF_CANCEL_BUTTON;cfg.nDefaultButton=IDYES;
 cfg.cButtons=n;cfg.pButtons=buttonsList;
 int choice=IDCANCEL;
 typedef HRESULT (WINAPI *DialogFn)(const TASKDIALOGCONFIG*,int*,int*,BOOL*);
 DialogFn show=(DialogFn)GetProcAddress(GetModuleHandleW(L"comctl32.dll"),"TaskDialogIndirect");
 if(show&&SUCCEEDED(show(&cfg,&choice,NULL,NULL)))return choice;
 // Development builds without a common-controls manifest.
 choice=MessageBoxW(win,question,L"QviqPad",MB_YESNOCANCEL|MB_ICONWARNING);
 if(choice==IDNO&&allowDraft){
  choice=MessageBoxW(win,L"Оставить черновик для следующего запуска?\n«Нет» удалит несохранённые изменения.",page->name,MB_YESNOCANCEL|MB_ICONWARNING);
  if(choice==IDYES)return 100;
 }
 return choice;
}
int bp_convert(int mode,const char *src,size_t n,char *dst,size_t cap){
 int cp=mode%10==4?1251:CP_UTF8,k;
 if(!n)return 0;
 if(mode<10){
  k=MultiByteToWideChar(cp,MB_ERR_INVALID_CHARS,src,(int)n,(LPWSTR)dst,(int)cap/2);
  return k?k*2:-1;
 }
 BOOL bad=FALSE;
 k=WideCharToMultiByte(cp,cp==1251?WC_NO_BEST_FIT_CHARS:WC_ERR_INVALID_CHARS,
 (LPCWSTR)src,(int)n/2,dst,(int)cap,NULL,cp==1251?&bad:NULL);
 return k&&!bad?k:-1;
}
static const WCHAR *filename(void){const WCHAR *p=wcsrchr(path,L'\\');return p?p+1:(*path?path:L"Без имени");}
static WCHAR filters[8192];
static int used;
void bp_filter(const char *name,size_t nn,const char *pattern,size_t np){
 if(!nn||!np||used+nn+np+3>_countof(filters))return;
 utf(filters+used,(int)nn+1,name,nn);
 used+=(int)wcslen(filters+used)+1;
 utf(filters+used,(int)np+1,pattern,np);
 used+=(int)wcslen(filters+used)+1;
 filters[used]=0;
}
static DWORD filterIndex(const WCHAR *file){
 if(!*file)return 2;
 const WCHAR *ext=wcsrchr(file,L'.');
 if(!ext)return 1;
 size_t n=wcslen(ext);
 const WCHAR *p=filters;
 for(DWORD index=1;*p;index++){
  p+=wcslen(p)+1;
  const WCHAR *item=p;
  while(*item){
   size_t len=wcscspn(item,L";");
   if(len==n+1&&_wcsnicmp(item+1,ext,n)==0)return index;
   item+=len;
   if(*item)item++;
  }
  p+=wcslen(p)+1;
 }
 return 1;
}
static int collectFiles(const WCHAR *buffer){
 // Explorer returns either one absolute path or a directory and a list of names.
 const WCHAR *name=buffer+wcslen(buffer)+1;
 size_t dir=wcslen(buffer);
 if(!dir||dir>=N)return 0;
 if(!*name){wcscpy_s(candidate,N,buffer);return 1;}
 int count=0;
 for(const WCHAR *s=name;*s;s+=wcslen(s)+1){
  if(dir+wcslen(s)+2>N||++count>MAXT-pendingCount)return 0;
 }
 int old=pendingCount;
 while(*name){
  WCHAR file[N];
  swprintf_s(file,N,L"%s%s%s",buffer,buffer[dir-1]=='\\'?L"":L"\\",name);
  if(!queueFile(file)){
   while(pendingCount>old)free(pending[--pendingCount]);
   return 0;
  }
  name+=wcslen(name)+1;
 }
 nextFile();return 1;
}
int bp_choose(int save){
 int pick=pickFile(save);if(pick!=USE_SYSTEM)return pick==IDOK;
 OPENFILENAMEW of={sizeof(of)}; of.hwndOwner=win; of.lpstrFile=candidate;of.nMaxFile=N;
 *candidate=0;if(save&&*path)wcscpy_s(candidate,N,path);
 of.lpstrFilter=filters;
 of.nFilterIndex=save?filterIndex(path):1;
 of.lpstrDefExt=save?L"":NULL;
 of.Flags=OFN_EXPLORER|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_HIDEREADONLY|
 (save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
 if(save)return GetSaveFileNameW(&of);
 WCHAR *files=calloc(2*N,sizeof(WCHAR));
 if(!files)return 0;
 of.lpstrFile=files;of.nMaxFile=2*N;of.Flags|=OFN_ALLOWMULTISELECT;
 int chosen=GetOpenFileNameW(&of);
 int ok=chosen&&collectFiles(files);
 if(!ok&&(chosen||CommDlgExtendedError()==FNERR_BUFFERTOOSMALL))
  notice(win,L"Не удалось открыть всю группу. Выберите меньше файлов или сократите путь.",MB_ICONWARNING);
 free(files);return ok;
}
int bp_size(void){
 input=CreateFileW(candidate,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
 if(input==INVALID_HANDLE_VALUE)return GetLastError()==ERROR_FILE_NOT_FOUND?-2:-1;
 LARGE_INTEGER size;
 if(!GetFileSizeEx(input,&size)||size.QuadPart>MAXCHARS){CloseHandle(input);return -3;}
 return (int)size.QuadPart;
}
int bp_read(char *dst,size_t len){
 DWORD n=0;int ok=!len||(ReadFile(input,dst,(DWORD)len,&n,NULL)&&n==len);
 CloseHandle(input);return ok;
}
static int conflict(void){
 WIN32_FILE_ATTRIBUTE_DATA now={0};wcscpy_s(candidate,N,path);
 GetFileAttributesExW(path,GetFileExInfoStandard,&now);
 return CompareFileTime(&stamp.ftLastWriteTime,&now.ftLastWriteTime)||stamp.nFileSizeLow!=now.nFileSizeLow||stamp.nFileSizeHigh!=now.nFileSizeHigh;
}
int bp_write(const char *src,size_t len){
 WCHAR tmp[N];
 if(wcslen(candidate)>N-64)return 0;
 HANDLE h=INVALID_HANDLE_VALUE;
 for(int i=0;i<20;i++){
  swprintf_s(tmp,N,L"%s.qviqpad-%lu-%llu-%d.tmp",candidate,GetCurrentProcessId(),GetTickCount64(),i);
  h=CreateFileW(tmp,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
  if(h!=INVALID_HANDLE_VALUE)break;
  if(GetLastError()!=ERROR_FILE_EXISTS)return 0;
 }
 if(h==INVALID_HANDLE_VALUE)return 0;
 DWORD wrote=0;
 int ok=(!len||(WriteFile(h,src,(DWORD)len,&wrote,NULL)&&wrote==len))&&FlushFileBuffers(h);
 CloseHandle(h);
 if(ok){
  DWORD a=GetFileAttributesW(candidate);
  if(a==INVALID_FILE_ATTRIBUTES)ok=MoveFileExW(tmp,candidate,MOVEFILE_WRITE_THROUGH);
  else if(a&(FILE_ATTRIBUTE_READONLY|FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))ok=0;
  else ok=ReplaceFileW(candidate,tmp,NULL,0,NULL,NULL);
 }
 if(!ok)DeleteFileW(tmp);
 return ok;
}
static int length(void){GETTEXTLENGTHEX g={GTL_PRECISE|GTL_NUMCHARS,1200};return (int)send(EM_GETTEXTLENGTHEX,&g,0);}
int bp_get(char *dst,size_t cap){
 GETTEXTEX g={(DWORD)cap,GT_DEFAULT,1200,NULL,NULL};
 return (int)send(EM_GETTEXTEX,&g,dst)*2;
}
static LRESULT CALLBACK editProc(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
static void layout(void);
static void theme(void);
static void status(void);
#include "syntax.h"
static void setFont(void){
 int changed=(int)send(EM_GETMODIFY,0,0);
 DWORD mask=(DWORD)send(EM_SETEVENTMASK,0,0);
 ITextDocument *doc=model();
 if(doc)ITextDocument_Undo(doc,tomSuspend,NULL);
 HFONT old=body;body=CreateFontIndirectW(&lf);send(WM_SETFONT,body,TRUE);
 if(doc){ITextDocument_Undo(doc,tomResume,NULL);ITextDocument_Release(doc);}
 send(EM_SETMODIFY,changed,0);send(EM_SETEVENTMASK,0,mask);
 if(old)DeleteObject(old);
 send(EM_SETZOOM,zoom,100);
}
int bp_set(const char *src,size_t n){
 HWND old=edit;
 edit=CreateWindowExW(0,MSFTEDIT_CLASS,L"",WS_CHILD|ES_NOOLEDRAGDROP|ES_MULTILINE|ES_WANTRETURN|ES_NOHIDESEL|ES_AUTOVSCROLL|WS_VSCROLL|WS_HSCROLL|ES_AUTOHSCROLL,0,0,1,1,win,(HMENU)99,inst,NULL);
 if(!edit){edit=old;return 0;}
 send(EM_SETTEXTMODE,TM_RICHTEXT|TM_MULTILEVELUNDO|TM_MULTICODEPAGE,0);
 send(EM_EXLIMITTEXT,0,MAXCHARS);
 send(EM_SETUNDOLIMIT,512,0);
 send(EM_SETTARGETDEVICE,0,wrap?0:1);
 PlainInput data={(const BYTE*)src,n>2?n-2:0};
 EDITSTREAM stream={(DWORD_PTR)&data,0,supplyPlain};
 send(EM_STREAMIN,SF_TEXT|SF_UNICODE,&stream);
 if(stream.dwError||n<2||length()!=(int)(n/2)-1){DestroyWindow(edit);edit=old;return 0;}
 send(EM_EMPTYUNDOBUFFER,0,0);send(EM_SETMODIFY,0,0);
 send(EM_SETEVENTMASK,0,ENM_CHANGE|ENM_SELCHANGE|ENM_SCROLL);
 if(old)DestroyWindow(old);
 if(!restoring||!*path)page->mode=0;
 page->language=0;
 page->view=edit;SetWindowSubclass(edit,editProc,1,0);
 setFont();theme();layout();
 send(EM_EMPTYUNDOBUFFER,0,0);send(EM_SETMODIFY,0,0);
 ShowWindow(edit,SW_SHOW);SetFocus(edit);
 send(EM_SETSEL,0,0);send(WM_VSCROLL,SB_TOP,0);
 return 1;
}
static void syncTitle(void){
 int unsaved=extra||send(EM_GETMODIFY,0,0);
 if(dirty!=unsaved){
  page->changed=dirty=unsaved;
  if(*path)wcsncpy_s(page->name,340,filename(),_TRUNCATE);
  else swprintf_s(page->name,340,L"Без имени %d",page->serial);
  swprintf_s(title,N+100,L"%s%s  —  QviqPad",dirty?L"●  ":L"",page->name);
  SetWindowTextW(win,title);
  WCHAR buf[420];
  swprintf_s(buf,420,L"%s%s",page->name,dirty?L" — есть изменения":L"");
  SetWindowTextW(page->tab,buf);
  swprintf_s(buf,420,L"Закрыть вкладку %s",page->name);
  SetWindowTextW(page->close,buf);
  InvalidateRect(page->tab,NULL,FALSE);InvalidateRect(page->close,NULL,FALSE);
 }
}
static void gutterUpdate(void){
 if(!numbers)return;
 RECT r;GetClientRect(win,&r);r.top=topInset-D(8);r.right=gutter;r.bottom-=D(36);InvalidateRect(win,&r,FALSE);
}
static void status(void){
 RECT r;GetClientRect(win,&r);r.top=r.bottom-D(36);InvalidateRect(win,&r,FALSE);gutterUpdate();
}
static void theme(void){
 syncGlass(0);
 send(EM_SETBKGNDCOLOR,0,paper());
 applyColors(NULL,0,0);page->relex=1;
 page->revision=revision;page->scaled=zoom;
 RedrawWindow(win,NULL,NULL,RDW_INVALIDATE|RDW_ALLCHILDREN);
}
static void place(HWND h,int x,int y,int w,int ht){
 MoveWindow(h,x,y,w,ht,TRUE);ShowWindow(h,SW_SHOWNA);
}
static void layout(void){
 RECT r;GetClientRect(win,&r);int width=r.right;
 compact=width<D(640);
 int shortSave=width<D(720)&&!compact;
 int top=compact?D(86):D(48);
 topInset=top+D(62);syncGlass(0);
 int digitsCount=1;
 if(edit&&numbers){int z=(int)send(EM_GETLINECOUNT,0,0);while(z>=10){z/=10;digitsCount++;}}
 gutter=numbers?D(28+8*max(3,digitsCount)):0;
 int start=gutter+D(numbers?16:24);
 if(edit)MoveWindow(edit,start,topInset,max(1,width-start),max(1,r.bottom-topInset-D(40)),TRUE);
 int x=D(10);int widths[]={56,70,62,48,74};
 for(int i=0;i<5&&i<buttonCount;i++){
  int w=D(widths[i]);place(buttons[i],x,D(compact?0:3),w,D(42));x+=w;
 }
 if(buttonCount==13){
  int saveW=D(shortSave?42:121),y=D(compact?42:3),sx=width-D(12)-saveW;
  int left=compact?D(10):sx-D(223);
  for(int i=6;i<10;i++)place(buttons[i],left+D((i-6)*42),y,D(42),D(42));
  place(buttons[12],left+D(168),y,D(42),D(42));
  place(buttons[10],sx,y,saveW,D(42));
  place(buttons[11],width-D(52),top+D(2),D(44),D(42));
 }
 int avail=width-D(118),slots=max(1,avail/D(148));
 slots=min(total,slots);
 if(active<first)first=active;
 if(active>=first+slots)first=active-slots+1;
 first=max(0,min(first,total-slots));
 int tw=slots?min(D(228),avail/slots):0;
 x=D(12);
 for(int i=0;i<total;i++){
  Sheet *p=sheets[i];
  p->width=0;
  if(i<first||i>=first+slots){
   ShowWindow(p->tab,SW_HIDE);ShowWindow(p->close,SW_HIDE);continue;
  }
  p->origin=x;p->width=tw-D(6);
  place(p->tab,x,top+D(1),p->width-D(42),D(44));
  place(p->close,x+p->width-D(42),top+D(1),D(42),D(44));
  x+=tw;
 }
 if(buttonCount==13)place(buttons[5],x+D(3),top+D(2),D(44),D(42));
 InvalidateRect(win,NULL,FALSE);
}
static int measure(HDC dc,HFONT font,const WCHAR *s);
static void tabTitle(HDC dc,RECT r,const WCHAR *name,HFONT f,COLORREF color){
 int available=r.right-r.left;
 if(measure(dc,f,name)<=available){label(dc,r,name,f,color,DT_LEFT);return;}
 const WCHAR *ext=wcsrchr(name,L'.');
 if(!ext||wcslen(ext)>7)ext=wcsrchr(name,L' ');
 if(!ext||wcslen(ext)>7||measure(dc,f,ext)>available-D(22))ext=name+wcslen(name);
 WCHAR text[360];int keep=(int)(ext-name);
 while(keep>0){
  keep--;
  if(keep&&name[keep-1]>=0xd800&&name[keep-1]<=0xdbff)keep--;
  swprintf_s(text,360,L"%.*s…%s",keep,name,ext);
  if(measure(dc,f,text)<=available){label(dc,r,text,f,color,DT_LEFT);return;}
 }
 label(dc,r,name,f,color,DT_LEFT);
}
static DWORD blend(DWORD a,DWORD b,int t){
 return RGB((GetRValue(a)*(255-t)+GetRValue(b)*t)/255,
            (GetGValue(a)*(255-t)+GetGValue(b)*t)/255,
            (GetBValue(a)*(255-t)+GetBValue(b)*t)/255);
}
// The title and close button share one rounded silhouette but remain distinct keyboard targets.
static void capsule(HDC dc,int left,int right,int top,int height,DWORD bg,DWORD fg){
 double rad=height/2.0;
 for(int y=0;y<height;y++){
  double dy=y+.5-rad;
  double inset=rad-sqrt(max(0.,rad*rad-dy*dy));
  int ix=(int)inset;
  fill(dc,(RECT){left+ix+1,top+y,right-ix-1,top+y+1},fg);
  DWORD edge=blend(fg,bg,(int)((inset-ix)*255));
  SetPixelV(dc,left+ix,top+y,edge);SetPixelV(dc,right-ix-1,top+y,edge);
 }
}
static void buttonContents(DRAWITEMSTRUCT *di,Lens *lens){
 int id=di->CtlID,i=id-200;RECT r=di->rcItem;HDC dc=di->hDC;
 int w=r.right,h=r.bottom,cx=w/2,cy=h/2,focus=!!(di->itemState&ODS_FOCUS);
 int hover=hot==id,pressed=!!(di->itemState&ODS_SELECTED);
 if(id>=1000){
  int n=id%1000;if(n>=total)return;
  Sheet *p=sheets[n];int currentTab=n==active;
  DWORD fg=currentTab?RGB(245,250,255):ink();
  DWORD bg=currentTab?RGB(21,53,82):(dark?RGB(44,67,96):RGB(244,248,255));
  if(hot>=1000&&hot%1000==n)bg=currentTab?RGB(25,66,104):(dark?RGB(56,82,115):paper());
  if(pressed&&id<2000)bg=blend(bg,cobalt(),58);
  int left=id<2000?0:w-p->width;
  if(lens){
   *lens=(Lens){p->width,h,-left,currentTab,hot>=1000&&hot%1000==n,pressed,1,bg};
   fill(dc,r,bg);
  }else{
   fill(dc,r,rail());
   capsule(dc,left,left+p->width,D(3),h-2*D(3),rail(),bg);
  }
  if(id<2000){
   DWORD ic=currentTab?RGB(155,213,255):accent();
   mark(dc,9,D(22),cy,18,ic,bg);
   int pad=p->changed?D(15):0;
   tabTitle(dc,(RECT){D(37),0,w-pad,h},p->name,currentTab?strong:ui,fg);
   if(p->changed)capsule(dc,w-D(10),w-D(2),cy-D(4),2*D(4),bg,currentTab?RGB(255,199,100):accent());
  }else{
   cx-=D(1);
   DWORD hoverBg=currentTab?RGB(52,93,137):tint();
   if(hover||focus)capsule(dc,cx-D(12),cx+D(12),cy-D(12),D(24),bg,pressed?cobalt():hoverBg);
   mark(dc,10,cx,cy,16,pressed?RGB(255,255,255):fg,hover||focus?(pressed?cobalt():hoverBg):bg);
  }
 }else{
  if(i<0||i>=buttonCount)return;
  int save=i==10,on=i==8&&wrap;
  DWORD base=i==5||i==11?rail():bar(),bg=base,fg=i<5?ink():(dark?RGB(215,229,251):RGB(53,74,108));
  fill(dc,r,base);
  if(on){bg=tint();fg=accent();}
  if(hover||focus)bg=(i==5||i==11)?(dark?RGB(35,62,96):paper()):line();
  if(pressed)bg=tint();
  if(save){bg=pressed?RGB(18,56,149):hover?RGB(25,72,180):cobalt();fg=RGB(255,255,255);}
  RECT inner=r;InflateRect(&inner,-D(save?4:5),-D(5));
  if(lens){
   int shape=save||i<5?2:3;
   if(i<5&&!hover&&!focus)shape=0;
   if(on){fg=RGB(255,255,255);bg=cobalt();}
   *lens=(Lens){w,h,0,save||on,hover,pressed,shape,bg};
   fill(dc,r,bg);
  }else if(bg!=base)buttonSurface(dc,inner,8,base,bg);
  if(i<5){
   WCHAR t[80];GetWindowTextW(di->hwndItem,t,80);label(dc,r,t,toolbarFont,fg,DT_CENTER);
  }else if(i==5){
   mark(dc,11,cx,cy,19,fg,bg);
  }else if(i==11){
   mark(dc,12,cx,cy,17,fg,bg);
  }else if(i==12){
   mark(dc,13,cx,cy,19,fg,bg);
  }else if(save&&w>D(60)){
   int icon=D(16),gap=D(7),offset=(w-measure(dc,saveFont,L"Сохранить")-icon-gap)/2;
   mark(dc,5,offset+icon/2,cy,16,fg,bg);
   label(dc,(RECT){offset+icon+gap,0,w-D(4),h},L"Сохранить",saveFont,fg,DT_LEFT);
  }else mark(dc,i==9&&dark?6:i-5,cx,cy,18,fg,bg);
 }
 if(focus){
  HPEN pen=CreatePen(PS_SOLID,max(2,D(2)),accent());
  HGDIOBJ old=SelectObject(dc,pen),brush=SelectObject(dc,GetStockObject(HOLLOW_BRUSH));
  RoundRect(dc,1,1,w-1,h-1,D(14),D(14));SelectObject(dc,brush);SelectObject(dc,old);DeleteObject(pen);
 }
}
static void drawButton(DRAWITEMSTRUCT *di){
 Plane p;
 if(!glassVisible||!planeNew(&p,di->hDC,di->rcItem.right,di->rcItem.bottom)){
  buttonContents(di,NULL);return;
 }
 POINT at={0};MapWindowPoints(di->hwndItem,win,&at,1);
 DRAWITEMSTRUCT copy=*di;copy.hDC=p.dc;Lens lens={0};
 buttonContents(&copy,&lens);glassLens(&p,lens,at);
 BitBlt(di->hDC,0,0,p.w,p.h,p.dc,0,0,SRCCOPY);planeFree(&p);
}
static ITextDocument *model(void){
 const IID iid={0x8cc497c0,0xa1df,0x11ce,{0x80,0x98,0x00,0xaa,0x00,0x47,0xbe,0x5d}};
 IUnknown *ole=NULL;ITextDocument *doc=NULL;
 if(send(EM_GETOLEINTERFACE,0,&ole)&&ole){IUnknown_QueryInterface(ole,&iid,(void**)&doc);IUnknown_Release(ole);}
 return doc;
}
static int logical(ITextDocument *doc,int offset,int fallback,int *base){
 LONG number=0,firstChar=0;ITextRange *range=NULL;
 if(doc&&SUCCEEDED(ITextDocument_Range(doc,offset,offset,&range))&&range){
  ITextRange_GetIndex(range,tomParagraph,&number);
  ITextRange_StartOf(range,tomParagraph,tomMove,NULL);
  ITextRange_GetStart(range,&firstChar);
  ITextRange_Release(range);
  if(number>0){*base=firstChar;return number;}
 }
 return fallback;
}
static int measure(HDC dc,HFONT font,const WCHAR *s){
 SIZE size;HFONT old=SelectObject(dc,font);GetTextExtentPoint32W(dc,s,(int)wcslen(s),&size);SelectObject(dc,old);return size.cx;
}
static void render(HDC dc,RECT r,RECT clip){
 int w=r.right,h=r.bottom,top=topInset-D(62),bottom=h-D(36);
 fill(dc,clip,paper());
 if(clip.top<=topInset){
  fill(dc,(RECT){0,0,w,top},bar());
  fill(dc,(RECT){0,top,w,top+D(46)},rail());
  fill(dc,(RECT){0,top,w,top+1},line());
  fill(dc,(RECT){0,top+D(46),w,top+D(46)+1},line());

 }
 if(!edit||clip.bottom<topInset-D(12))return;
 CHARRANGE s={0};send(EM_EXGETSEL,0,&s);
 int row=(int)send(EM_EXLINEFROMCHAR,0,s.cpMin),base=(int)send(EM_LINEINDEX,row,0);
 ITextDocument *doc=wrap?model():NULL;
 int cur=logical(doc,s.cpMin,row+1,&base);
 if(numbers&&clip.left<gutter&&clip.top<bottom){
  int firstRow=(int)send(EM_GETFIRSTVISIBLELINE,0,0);
  int lines=(int)send(EM_GETLINECOUNT,0,0);
  int localBase=(int)send(EM_LINEINDEX,firstRow,0),firstChar=localBase;
  int num=logical(doc,localBase,firstRow+1,&localBase);
  int state=SaveDC(dc);IntersectClipRect(dc,0,topInset-D(4),gutter,bottom-D(4));
  fill(dc,(RECT){gutter-1,topInset-D(3),gutter,bottom-D(10)},line());
  for(int j=firstRow;j<lines;j++){
   LONG offset=(LONG)send(EM_LINEINDEX,j,0);if(offset<0)break;
   POINTL pt={0};send(EM_POSFROMCHAR,&pt,offset);
   int y=topInset+pt.y;if(y>=bottom)break;
   if(j==firstRow){if(localBase!=firstChar)continue;}
   else if(wrap&&doc&&offset>0){
    WCHAR prev[3]={0};TEXTRANGEW slice={{offset-1,offset},prev};send(EM_GETTEXTRANGE,0,&slice);
    if(prev[0]!=13&&prev[0]!=10)continue;
    num++;
   }else num++;
   WCHAR count[24];swprintf_s(count,24,L"%d",num);
   int ht=MulDiv(abs(lf.lfHeight),zoom,100)+D(3);
   if(j+1<lines){POINTL next={0};send(EM_POSFROMCHAR,&next,send(EM_LINEINDEX,j+1,0));if(next.y>pt.y)ht=next.y-pt.y;}
   int on=num==cur;
   if(on)pill(dc,(RECT){D(7),y,gutter-D(6),y+ht},5,tint());
   label(dc,(RECT){D(2),y,gutter-D(12),y+ht},count,digits,on?accent():muted(),DT_RIGHT);
  }
  RestoreDC(dc,state);
 }
 if(doc)ITextDocument_Release(doc);
 if(clip.bottom<bottom)return;
 fill(dc,(RECT){0,bottom,w,h},bar());fill(dc,(RECT){0,bottom,w,bottom+1},line());
 const WCHAR *enc[]={L"UTF-8",L"UTF-8 BOM",L"UTF-16 LE",L"UTF-16 BE",L"Windows-1251"};
 const WCHAR *end[]={L"CRLF",L"LF",L"CR"};
 WCHAR pos[120],count[100],scale[30];
 swprintf_s(pos,120,L"Стр. %d, стлб. %d",cur,s.cpMin-base+1);
 if(s.cpMax>s.cpMin)swprintf_s(count,100,L"Выделено %d из %d",s.cpMax-s.cpMin,length());
 else swprintf_s(count,100,L"Знаков %d",length());
 swprintf_s(scale,30,L"%d%%",zoom);
 const WCHAR *parts[]={enc[encoding],end[ending],scale,languages[language()].name};
 int right=w-D(18),x=D(16);
 for(int i=0;i<4;i++){
  if(i==3&&(w<D(750)||language()==1))continue;
  if(i==1&&w<D(550))continue;
  int width=measure(dc,statusFont,parts[i]);
  label(dc,(RECT){right-width,bottom,right,h},parts[i],statusFont,i==0?accent():muted(),DT_RIGHT);
  right-=width+D(15);
  fill(dc,(RECT){right,bottom+D(11),right+1,h-D(11)},line());right-=D(15);
 }
 const WCHAR *msg=sessionError?L"Сбой автосохранения":dirty?(page->needsWrite?L"Есть изменения":L"Черновик сохранён"):*path?L"Сохранено":L"Новый файл";
 mark(dc,dirty?8:*path?7:9,x+D(8),bottom+D(18),16,dirty?accent():muted(),bar());x+=D(23);
 int room=right-x-measure(dc,statusFont,pos);
 int mw=measure(dc,statusFont,msg);
 if(room>mw+D(24)){
  label(dc,(RECT){x,bottom,x+mw,bottom+D(36)},msg,statusFont,dirty?accent():muted(),DT_LEFT);
  x+=mw+D(16);fill(dc,(RECT){x,bottom+D(11),x+1,h-D(11)},line());x+=D(16);
 }
 label(dc,(RECT){x,bottom,right,h},pos,statusFont,muted(),DT_LEFT);
 x+=measure(dc,statusFont,pos)+D(23);
 if(x+measure(dc,statusFont,count)<right)label(dc,(RECT){x,bottom,right,h},count,statusFont,muted(),DT_LEFT);
}
static void paint(void){
 PAINTSTRUCT ps;HDC dc=BeginPaint(win,&ps);RECT r;GetClientRect(win,&r);
 RECT c=ps.rcPaint;int w=c.right-c.left,h=c.bottom-c.top;
 if(w>0&&h>0){
  Plane p;
  if(planeNew(&p,dc,w,h)){
   SetViewportOrgEx(p.dc,-c.left,-c.top,NULL);
   render(p.dc,r,c);
   if(glassVisible)glassBars(&p,c.left,c.top,r.bottom);
   BitBlt(dc,c.left,c.top,w,h,p.dc,c.left,c.top,SRCCOPY);
   planeFree(&p);
  }else render(dc,r,c);
 }
 EndPaint(win,&ps);
}
static LRESULT CALLBACK buttonProc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data){
 int key=GetDlgCtrlID(h);
 if(m==WM_SETCURSOR){SetCursor(LoadCursorW(NULL,IDC_HAND));return TRUE;}
 if(m==WM_MOUSEMOVE&&glassVisible){
  POINT pos={GET_X_LPARAM(l),GET_Y_LPARAM(l)};MapWindowPoints(h,win,&pos,1);
  if(abs(pos.x-gleam.x)+abs(pos.y-gleam.y)>=D(2)){
   gleam=pos;InvalidateRect(h,NULL,FALSE);
   if(key>=1000&&key%1000<total){
    InvalidateRect(sheets[key%1000]->tab,NULL,FALSE);InvalidateRect(sheets[key%1000]->close,NULL,FALSE);
   }
  }
 }
 if(m==WM_MOUSEMOVE&&hot!=key){
  hot=key;TRACKMOUSEEVENT t={sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);
  InvalidateRect(h,NULL,FALSE);if(key>=1000&&key%1000<total){InvalidateRect(sheets[key%1000]->tab,NULL,FALSE);InvalidateRect(sheets[key%1000]->close,NULL,FALSE);}
 }else if(m==WM_MOUSELEAVE){
  if(hot==key)hot=-1;
  if(key>=1000&&key%1000<total){InvalidateRect(sheets[key%1000]->tab,NULL,FALSE);InvalidateRect(sheets[key%1000]->close,NULL,FALSE);}
  InvalidateRect(h,NULL,FALSE);
 }else if(m==WM_MBUTTONUP&&key>=1000){PostMessageW(win,FIRE,2000+key%1000,0);return 0;}
 return DefSubclassProc(h,m,w,l);
}
static HWND createButton(const WCHAR *text,int key){
 HWND b=CreateWindowExW(0,L"BUTTON",text,WS_CHILD|BS_OWNERDRAW|WS_TABSTOP,0,0,1,1,win,(HMENU)(INT_PTR)key,inst,NULL);
 if(b)SetWindowSubclass(b,buttonProc,1,0);
 return b;
}
static LRESULT CALLBACK editProc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data){
 if(m==WM_PASTE)return DefSubclassProc(h,EM_PASTESPECIAL,CF_UNICODETEXT,0);
 LRESULT res=DefSubclassProc(h,m,w,l);
 if(h==edit&&(m==WM_MOUSEWHEEL||m==WM_VSCROLL||m==WM_HSCROLL||m==WM_SIZE||m==EM_SCROLLCARET||m==EM_SETZOOM))recolorSoon(0);
 if(h==edit&&(m==WM_MOUSEWHEEL||m==WM_VSCROLL||m==EM_SCROLLCARET||m==WM_KEYDOWN||m==EM_SETZOOM))gutterUpdate();
 return res;
}
static void addButton(const WCHAR *s){
 int i=buttonCount++;
 buttons[i]=createButton(s,200+i);
 if(i>=5){TOOLINFOW ti={sizeof(ti)};ti.uFlags=TTF_IDISHWND|TTF_SUBCLASS;ti.hwnd=win;ti.uId=(UINT_PTR)buttons[i];ti.lpszText=(LPWSTR)s;
 SendMessageW(tool,TTM_ADDTOOLW,0,(LPARAM)&ti);}
}
static void unload(Sheet *p){
 free(p->styles);
 if(p->view)DestroyWindow(p->view);
 if(p->face)DeleteObject(p->face);
 if(p->tab)DestroyWindow(p->tab);
 if(p->close)DestroyWindow(p->close);
 free(p);
}
static void activate(int index){
 if(index<0||index>=total)return;
 if(edit&&index!=active)ShowWindow(edit,SW_HIDE);
 active=index;edit=page->view;dirty=-1;extra=0;
 if(page->revision!=revision){
  int modified=(int)send(EM_GETMODIFY,0,0);
  send(EM_SETTARGETDEVICE,0,wrap?0:1);setFont();theme();send(EM_SETMODIFY,modified,0);
 }
 if(page->scaled!=zoom){send(EM_SETZOOM,zoom,100);page->scaled=zoom;}
 layout();ShowWindow(edit,SW_SHOWNA);SetFocus(edit);
 for(int i=0;i<total;i++)if(sheets[i]->width){
  InvalidateRect(sheets[i]->tab,NULL,FALSE);InvalidateRect(sheets[i]->close,NULL,FALSE);
 }
}
int bp_tab(int op,int index){
 if(op==1){
  if(total>=MAXT)return -1;
  Sheet *p=calloc(1,sizeof(Sheet));if(!p)return -1;
  p->tab=createButton(L"",1000+total);p->close=createButton(L"",2000+total);
  if(!p->tab||!p->close){unload(p);return -1;}
  int prev=active;
  if(edit)ShowWindow(edit,SW_HIDE);
  active=total++;sheets[active]=p;edit=NULL;p->serial=++serial;
  if(!bp_set("\0",2)){
   total--;unload(p);if(total)activate(prev);return -1;
  }
  extra=0;dirty=-1;syncTitle();
 }else if(op==0)activate(index);
 else if(op==2&&total>1){
  int n=active;
  Sheet *closed=page;edit=NULL;unload(closed);
  for(int i=n;i<total-1;i++){
   sheets[i]=sheets[i+1];
   SetWindowLongPtrW(sheets[i]->tab,GWLP_ID,1000+i);SetWindowLongPtrW(sheets[i]->close,GWLP_ID,2000+i);
  }
  total--;hot=-1;activate(min(total-1,max(0,index)));
 }else if(op==3){
  for(int i=0;i<total;i++)if(*candidate&&!_wcsicmp(candidate,sheets[i]->file))return i;
  return -1;
 }else if(op==5)return index>=0&&index<total&&sheets[index]->changed;
 return active;
}
#include "menus.h"
#include "panels.h"
static void tabList(void){
 HMENU list=CreatePopupMenu();RECT r;GetWindowRect(buttons[11],&r);
 for(int i=0;i<total;i++){
  WCHAR text[680];int pos=0;
  if(sheets[i]->changed){text[pos++]=0x25CF;text[pos++]=' ';}
  for(const WCHAR *s=sheets[i]->name;*s&&pos<676;s++){if(*s=='&')text[pos++]='&';text[pos++]=*s;}
  text[pos]=0;AppendMenuW(list,MF_STRING|(i==active?MF_CHECKED:0),1000+i,text);
 }
 int cmd=trackChoices(win,list,1,r.right,r.bottom);
 DestroyMenu(list);SetFocus(edit);if(cmd)PostMessageW(win,FIRE,cmd,0);
}
static int navigate(MSG m,int shift){
 HWND order[16];int n=0,at=-1;
 for(int i=0;i<5;i++)order[n++]=buttons[i];
 for(int i=6;i<10;i++)order[n++]=buttons[i];
 order[n++]=buttons[12];order[n++]=buttons[10];
 order[n++]=page->tab;order[n++]=page->close;order[n++]=buttons[5];order[n++]=buttons[11];
 for(int i=0;i<n;i++)if(m.hwnd==order[i])at=i;
 if(m.wParam==VK_F6){SetFocus(at<0?order[0]:edit);return 1;}
 if(at<0)return 0;
 int key=GetDlgCtrlID(m.hwnd);
 if(m.wParam==VK_ESCAPE){SetFocus(edit);return 1;}
 if(m.wParam==VK_RETURN||m.wParam==VK_DOWN){SendMessageW(m.hwnd,BM_CLICK,0,0);return 1;}
 if(key>=1000&&(m.wParam==VK_LEFT||m.wParam==VK_RIGHT)){
  PostMessageW(win,FIRE,m.wParam==VK_LEFT?38:37,0);return 1;
 }
 if(m.wParam==VK_TAB||m.wParam==VK_LEFT||m.wParam==VK_RIGHT){
  int back=m.wParam==VK_LEFT||(m.wParam==VK_TAB&&shift);
  SetFocus(order[(at+n+(back?-1:1))%n]);return 1;
 }
 return 0;
}
void bp_menu(int id,const char *s,size_t n){
 WCHAR t[256];utf(t,256,s,n);
 if(!options)options=CreatePopupMenu();
 if(id==31||id==53||id==32||id==30||id==36){
  if(id==31)AppendMenuW(options,MF_SEPARATOR,0,NULL);
  AppendMenuW(options,MF_STRING,id,t);
 }
 if(!id){menu[++current]=CreatePopupMenu();addButton(t);return;}
 if(id==39){languageMenu(menu[current],t);return;}
 AppendMenuW(menu[current],id<0?MF_SEPARATOR:MF_STRING,id,t);
}
static void popup(int index){
 RECT r;GetWindowRect(buttons[index],&r);HMENU m=index==12?options:menu[index];
 CheckMenuItem(m,53,glass?MF_CHECKED:0);
 CheckMenuRadioItem(langMenu,3000,3000+LANGUAGE_COUNT-1,3000+page->mode,MF_BYCOMMAND);
 CheckMenuItem(m,36,numbers?MF_CHECKED:0);CheckMenuItem(m,30,wrap?MF_CHECKED:0);CheckMenuItem(m,31,dark?MF_CHECKED:0);
 CheckMenuRadioItem(m,40,44,40+encoding,MF_BYCOMMAND);CheckMenuRadioItem(m,50,52,50+ending,MF_BYCOMMAND);
 EnableMenuItem(m,10,send(EM_CANUNDO,0,0)?MF_ENABLED:MF_GRAYED);
 EnableMenuItem(m,11,send(EM_CANREDO,0,0)?MF_ENABLED:MF_GRAYED);
 int a=trackChoices(win,m,index==12,index==12?r.right:r.left,r.bottom+D(4));
 SetFocus(edit);if(a)PostMessageW(win,FIRE,a,0);
}
static void showSearch(int replace){
 if(IsWindow(searchBox))DestroyWindow(searchBox);
 CHARRANGE s;send(EM_EXGETSEL,0,&s);
 if(s.cpMax>s.cpMin&&s.cpMax-s.cpMin<1024)send(EM_GETSELTEXT,0,findbuf);
 fr=(FINDREPLACEW){sizeof(fr)};fr.hwndOwner=win;fr.lpstrFindWhat=findbuf;fr.wFindWhatLen=1024;
 fr.lpstrReplaceWith=repl;fr.wReplaceWithLen=1024;fr.Flags=FR_DOWN;
 searchState=(Panel){.kind=replace?REPLACE_PANEL:FIND_PANEL,.width=470,.height=replace?346:217,
  .titleText=replace?L"Найти и заменить":L"Найти",.primary=NEXT};
 if(panelDialog(&searchState,win)!=USE_SYSTEM)return;
 searchBox=replace?ReplaceTextW(&fr):FindTextW(&fr);
}

int bp_search(int mode){
 if(!*findbuf)return -1;
 int all=mode==26;
 int forward=mode==21||mode==25||all||(mode==24&&(fr.Flags&FR_DOWN));
 int flags=(fr.Flags&(FR_MATCHCASE|FR_WHOLEWORD))|(forward?FR_DOWN:0);
 CHARRANGE s;send(EM_EXGETSEL,0,&s);int len=length();
 FINDTEXTEXW f={0};f.lpstrText=findbuf;
 if(mode==25&&s.cpMax>s.cpMin){
  f.chrg=s;
  if(send(EM_FINDTEXTEXW,flags,&f)>=0&&f.chrgText.cpMin==s.cpMin&&f.chrgText.cpMax==s.cpMax){
   send(EM_REPLACESEL,TRUE,repl);send(EM_EXGETSEL,0,&s);len=length();
  }
 }
 f.chrg=(CHARRANGE){forward?s.cpMax:s.cpMin,forward?len:0};
 if(send(EM_FINDTEXTEXW,flags,&f)<0){
  if(all)return 0;
  f.chrg=(CHARRANGE){forward?0:len,forward?len:0};
  if(send(EM_FINDTEXTEXW,flags,&f)<0)return 0;
 }
 send(EM_EXSETSEL,0,&f.chrgText);
 if(all){
  if(len+((int)wcslen(repl)-(int)wcslen(findbuf))>MAXCHARS)return 0;
  send(EM_REPLACESEL,TRUE,repl);
  CHARRANGE end;send(EM_EXGETSEL,0,&end);
  if(end.cpMin==f.chrgText.cpMin&&end.cpMax==f.chrgText.cpMax)return 0;
 }else send(EM_SCROLLCARET,0,0);
 return 1;
}
static void printDoc(void){
 PRINTDLGW pd={sizeof(pd)};pd.hwndOwner=win;pd.Flags=PD_RETURNDC|PD_NOPAGENUMS|PD_NOSELECTION|PD_USEDEVMODECOPIESANDCOLLATE;pd.nCopies=1;
 int copies=1;int pick=pickPrinter(&pd,&copies);
 if(pick==IDOK||(pick==USE_SYSTEM&&PrintDlgW(&pd))){
  HDC dc=pd.hDC;DOCINFOW di={sizeof(di),filename()};FORMATRANGE fmt={0};
  fmt.hdc=fmt.hdcTarget=dc;fmt.chrg.cpMax=-1;
  fmt.rcPage.right=MulDiv(GetDeviceCaps(dc,HORZRES),1440,GetDeviceCaps(dc,LOGPIXELSX));
  fmt.rcPage.bottom=MulDiv(GetDeviceCaps(dc,VERTRES),1440,GetDeviceCaps(dc,LOGPIXELSY));
  fmt.rc=fmt.rcPage;InflateRect(&fmt.rc,-720,-720);
  int ok=StartDocW(dc,&di)>0;
  if(ok){
   int n=length();
   for(int copy=0;copy<copies&&ok;copy++){
   fmt.chrg.cpMin=0;
   while(fmt.chrg.cpMin<n){
    if(StartPage(dc)<=0){ok=0;break;}
    LONG next=(LONG)send(EM_FORMATRANGE,TRUE,&fmt);
    if(next<=fmt.chrg.cpMin||EndPage(dc)<=0){ok=0;break;}
    fmt.chrg.cpMin=next;
   }
   }
   send(EM_FORMATRANGE,0,0);if(ok)ok=EndDoc(dc)>0;else AbortDoc(dc);
  }
  DeleteDC(dc);if(!ok)notice(win,L"Печать прервана.",MB_ICONWARNING);
 }
 if(pd.hDevMode)GlobalFree(pd.hDevMode);if(pd.hDevNames)GlobalFree(pd.hDevNames);
}
static const WCHAR prefs[]=L"Software\\QviqPad\\Preferences";
static void settings(int save){
 DWORD size=sizeof(DWORD);
 if(save){
  RegSetKeyValueW(HKEY_CURRENT_USER,prefs,L"Numbers",REG_DWORD,&numbers,4);
  RegSetKeyValueW(HKEY_CURRENT_USER,prefs,L"Dark",REG_DWORD,&dark,4);
  RegSetKeyValueW(HKEY_CURRENT_USER,prefs,L"Wrap",REG_DWORD,&wrap,4);
  RegSetKeyValueW(HKEY_CURRENT_USER,prefs,L"Font",REG_BINARY,&lf,sizeof(lf));
 }else{
  RegGetValueW(HKEY_CURRENT_USER,prefs,L"LiquidGlass",RRF_RT_REG_DWORD,NULL,&glass,&size);
  RegGetValueW(HKEY_CURRENT_USER,prefs,L"Numbers",RRF_RT_REG_DWORD,NULL,&numbers,&size);
  RegGetValueW(HKEY_CURRENT_USER,prefs,L"Dark",RRF_RT_REG_DWORD,NULL,&dark,&size);
  RegGetValueW(HKEY_CURRENT_USER,prefs,L"Wrap",RRF_RT_REG_DWORD,NULL,&wrap,&size);
  size=sizeof(lf);LOGFONTW temp={0};
  if(RegGetValueW(HKEY_CURRENT_USER,prefs,L"Font",RRF_RT_REG_BINARY,NULL,&temp,&size)==0&&size==sizeof(temp)&&temp.lfHeight<0&&temp.lfHeight>=-400){lf=temp;lf.lfFaceName[LF_FACESIZE-1]=0;}
 }
}
int bp_action(int id){
 if(id>=3000&&id<3000+LANGUAGE_COUNT){
  page->mode=id-3000;page->needsWrite=1;status();SetFocus(edit);return 0;
 }
 switch(id){
 case 2:{WCHAR self[N];GetModuleFileNameW(NULL,self,N);ShellExecuteW(win,L"open",self,L"--new-window",NULL,SW_SHOWNORMAL);break;}
 case 6: printDoc();break;
 case 10:send(EM_UNDO,0,0);break;
 case 11:send(EM_REDO,0,0);break;
 case 12:send(WM_CUT,0,0);break;
 case 13:send(WM_COPY,0,0);break;
 case 14:send(WM_PASTE,0,0);break;
 case 15:send(WM_CLEAR,0,0);break;
 case 16:send(EM_SETSEL,0,-1);break;
 case 17:{WCHAR t[120],d[80];GetTimeFormatW(LOCALE_USER_DEFAULT,TIME_NOSECONDS,NULL,NULL,t,40);GetDateFormatW(LOCALE_USER_DEFAULT,DATE_SHORTDATE,NULL,NULL,d,70);wcscat_s(t,120,L" ");wcscat_s(t,120,d);send(EM_REPLACESEL,TRUE,t);break;}
 case 20:case 23:showSearch(id==23);return 0;
 case 53:
  glass=!glass;syncGlass(1);refreshSearch();
  if(RegSetKeyValueW(HKEY_CURRENT_USER,prefs,L"LiquidGlass",REG_DWORD,&glass,4)!=ERROR_SUCCESS)
   notice(win,L"Не удалось запомнить настройку «Жидкое стекло». Она действует до закрытия окна.",MB_ICONWARNING);
  break;
 case 36:numbers=!numbers;layout();settings(1);break;
 case 30:wrap=!wrap;revision++;page->revision=revision;send(EM_SETTARGETDEVICE,0,wrap?0:1);settings(1);layout();InvalidateRect(buttons[8],NULL,FALSE);break;
 case 31:dark=!dark;revision++;theme();refreshSearch();settings(1);break;
 case 32:{CHOOSEFONTW cf={sizeof(cf)};cf.hwndOwner=win;LOGFONTW f=lf;cf.lpLogFont=&f;cf.Flags=CF_SCREENFONTS|CF_INITTOLOGFONTSTRUCT|CF_FORCEFONTEXIST|CF_LIMITSIZE;cf.nSizeMin=6;cf.nSizeMax=100;
 int pick=pickFace(&f);if(pick==IDOK||(pick==USE_SYSTEM&&ChooseFontW(&cf))){revision++;lf=f;int m=(int)send(EM_GETMODIFY,0,0);setFont();theme();send(EM_SETMODIFY,m,0);settings(1);}break;}
 case 33:case 34:case 35:zoom=id==35?100:min(500,max(20,zoom+(id==33?10:-10)));send(EM_SETZOOM,zoom,100);page->scaled=zoom;layout();break;
 case 80:return length();
 case 81:return *path!=0;
 case 82:return conflict();
 case 83:wcscpy_s(path,N,candidate);ZeroMemory(&stamp,sizeof(stamp));GetFileAttributesExW(path,GetFileExInfoStandard,&stamp);send(EM_SETMODIFY,0,0);dirty=-1;page->needsWrite=1;page->metaOK=0;break;
 case 84:return !!send(EM_GETMODIFY,0,0);
 case 85:*path=0;send(EM_SETMODIFY,0,0);dirty=-1;break;
 case 86:send(WM_SETREDRAW,FALSE,0);send(EM_SETSEL,0,0);break;
 case 87:send(WM_SETREDRAW,TRUE,0);InvalidateRect(edit,NULL,TRUE);return 0;
 }
 SetFocus(edit);return 0;
}
#include "session.h"
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
 if(m==findmsg&&findmsg){
  if(fr.Flags&FR_DIALOGTERM)searchBox=NULL;
  else PostMessageW(h,FIRE,(fr.Flags&FR_REPLACEALL)?26:(fr.Flags&FR_REPLACE)?25:24,0);
  return 0;
 }
 switch(m){
 case WM_GETMINMAXINFO:((MINMAXINFO*)l)->ptMinTrackSize=(POINT){D(405),D(245)};return 0;
 
 case WM_CONTEXTMENU:if((HWND)w==edit){
   POINT pt={GET_X_LPARAM(l),GET_Y_LPARAM(l)};
   if(pt.x==-1&&pt.y==-1){GetCaretPos(&pt);ClientToScreen(edit,&pt);}
   HMENU sub=menu[1];EnableMenuItem(sub,10,send(EM_CANUNDO,0,0)?MF_ENABLED:MF_GRAYED);
   EnableMenuItem(sub,11,send(EM_CANREDO,0,0)?MF_ENABLED:MF_GRAYED);
   int cmd=trackChoices(h,sub,0,pt.x,pt.y);
   if(cmd)PostMessageW(h,FIRE,cmd,0);
   return 0;
  }break;
 case WM_MOUSEWHEEL:if((GetKeyState(VK_CONTROL)&0x8000)==0&&total>1){PostMessageW(h,FIRE,GET_WHEEL_DELTA_WPARAM(w)>0?38:37,0);return 0;}break;
 case WM_CLOSE:PostMessageW(h,FIRE,7,0);return 0;
 case WM_TIMER:if(w==61){KillTimer(win,61);autosavePending=0;if(!restoring)checkpoint(0);return 0;}break;
 case WM_QUERYENDSESSION:if(!restoring&&checkpoint(0))return TRUE;
  for(int i=0;i<total;i++)if(sheets[i]->changed)return FALSE;return TRUE;
 case WM_SETTINGCHANGE:case WM_THEMECHANGED:case WM_DWMCOMPOSITIONCHANGED:
  if(win&&h==win){syncGlass(1);refreshSearch();}break;
 case WM_SIZE:if(win&&w!=SIZE_MINIMIZED)layout();return 0;
 case WM_SETFOCUS:if(edit)SetFocus(edit);return 0;
 case WM_COMMAND:
  if((HWND)l==edit&&edit){if(HIWORD(w)==EN_VSCROLL||HIWORD(w)==EN_HSCROLL){gutterUpdate();recolorSoon(0);}if(HIWORD(w)==EN_CHANGE){recolorSoon(1);syncTitle();scheduleDraft();status();}
   if(HIWORD(w)==EN_MAXTEXT)notice(h,L"Достигнут предел объёма текста. Вставка могла быть неполной.",MB_ICONWARNING);
  }else if(LOWORD(w)>=1000&&LOWORD(w)<3000&&HIWORD(w)==BN_CLICKED){PostMessageW(h,FIRE,LOWORD(w),0);
  }else if(LOWORD(w)==212&&HIWORD(w)==BN_CLICKED){popup(12);
  }else if(LOWORD(w)==211&&HIWORD(w)==BN_CLICKED){tabList();
  }else if(LOWORD(w)>=200&&LOWORD(w)<211&&HIWORD(w)==BN_CLICKED){
   int i=LOWORD(w)-200;if(i<5)popup(i);else{SetFocus(edit);PostMessageW(h,FIRE,actions[i-5],0);}
  }return 0;
 case WM_NOTIFY:if(((NMHDR*)l)->code==EN_SELCHANGE)status();break;
 case WM_DROPFILES:{
   HDROP drop=(HDROP)w;UINT n=DragQueryFileW(drop,0xffffffff,NULL,0);WCHAR file[N];
   for(UINT i=0;i<n&&pendingCount<MAXT;i++)if(DragQueryFileW(drop,i,file,N))queueFile(file);
   DragFinish(drop);PostMessageW(h,WM_NULL,0,0);return 0;
  }
 case WM_COPYDATA:{
   COPYDATASTRUCT *copy=(COPYDATASTRUCT*)l;
   if(!shown||!IsWindowEnabled(h)||!copy||copy->dwData!=0x51565032||!copy->lpData||
      copy->cbData<4||copy->cbData>N*2||copy->cbData%2||!sameBuild((HWND)w))return FALSE;
   WCHAR *file=copy->lpData;
   if(file[copy->cbData/2-1]!=0||!queueFile(file))return FALSE;
   if(IsIconic(h))ShowWindow(h,SW_RESTORE);
   PostMessageW(h,WM_NULL,0,0);return TRUE;
  }
 case WM_DRAWITEM:drawButton((DRAWITEMSTRUCT*)l);return TRUE;
 case WM_ERASEBKGND:return 1;
 case WM_PAINT:if(win){paint();return 0;}break;
 case WM_LBUTTONDOWN:SetFocus(edit);return 0;
 case WM_DESTROY:PostQuitMessage(0);return 0;
 }
 return DefWindowProcW(h,m,w,l);
}
static HFONT font(int size,int weight,const WCHAR *name){
 return CreateFontW(-D(size),0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,name);
}
int bp_init(void){
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_SYSTEM_AWARE);
 dpi=GetDpiForSystem();inst=GetModuleHandleW(NULL);
 if(!LoadLibraryExW(L"Msftedit.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32))return -1;
 INITCOMMONCONTROLSEX ic={sizeof(ic),ICC_WIN95_CLASSES};InitCommonControlsEx(&ic);
 WNDCLASSW wc={0};wc.lpfnWndProc=proc;wc.hInstance=inst;wc.lpszClassName=L"QviqPad.Window";
 wc.hCursor=LoadCursorW(NULL,IDC_ARROW);wc.hIcon=LoadIconW(inst,MAKEINTRESOURCE(101));
 if(!wc.hIcon)wc.hIcon=LoadIconW(NULL,IDI_APPLICATION);
 RegisterClassW(&wc);findmsg=RegisterWindowMessageW(FINDMSGSTRINGW);
 ui=font(15,400,L"Segoe UI");statusFont=font(13,400,L"Segoe UI");strong=font(15,600,L"Segoe UI");digits=font(14,400,L"Consolas");
 toolbarFont=font(14,400,L"Segoe UI");saveFont=font(14,400,L"Segoe UI Semibold");
 lf.lfHeight=-D(17);lf.lfWeight=400;lf.lfQuality=CLEARTYPE_QUALITY;wcscpy_s(lf.lfFaceName,LF_FACESIZE,L"Consolas");settings(0);
 RECT r;SystemParametersInfoW(SPI_GETWORKAREA,0,&r,0);
 win=CreateWindowExW(WS_EX_ACCEPTFILES,wc.lpszClassName,L"QviqPad",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,min(D(930),r.right-r.left),min(D(640),r.bottom-r.top),NULL,NULL,inst,NULL);
 if(!win)return -1;
 tool=CreateWindowExW(WS_EX_TOPMOST,TOOLTIPS_CLASS,NULL,WS_POPUP|TTS_ALWAYSTIP|TTS_NOPREFIX,0,0,0,0,win,NULL,inst,NULL);
 styleTip(tool);
 if(bp_tab(1,0)<0)return -1;
 int argc=0;LPWSTR *argv=CommandLineToArgvW(GetCommandLineW(),&argc);
 if(argv&&argc>1){
  if(!wcscmp(argv[1],L"--new-window"))newWindow=1;
  else if(!wcsncmp(argv[1],L"--resume-window=",16))requestedSlot=_wtoi(argv[1]+16);
  else{DWORD k=GetFullPathNameW(argv[1],N,candidate,NULL);if(k>=N)*candidate=0;}
 }
 if(argv)LocalFree(argv);
 if(*candidate){
  HWND other=NULL;
  while((other=FindWindowExW(NULL,other,wc.lpszClassName,NULL))!=NULL){
   if(other==win||!IsWindowVisible(other)||!sameBuild(other))continue;
   COPYDATASTRUCT data={0x51565032,(DWORD)((wcslen(candidate)+1)*sizeof(WCHAR)),candidate};
   DWORD_PTR ok=0;
   if(SendMessageTimeoutW(other,WM_COPYDATA,(WPARAM)win,(LPARAM)&data,SMTO_ABORTIFHUNG|SMTO_BLOCK,1200,&ok)&&ok){
    SetForegroundWindow(other);DestroyWindow(win);return -1;
   }
   break;
  }
 }
 return *candidate?1:0;
}
void bp_refresh(int enc,int eol,int flag){
 encoding=enc;ending=eol;extra=flag;syncTitle();status();
 if(!shown&&!restoring){
  for(int i=0;i<ARRAYSIZE(tips);i++)addButton(tips[i]);
  layout();shown=1;ShowWindow(win,SW_SHOWNORMAL);UpdateWindow(win);SetFocus(edit);
 }
}
int bp_next(void){
 MSG m;
 for(;;){
  if(pendingCount)return nextFile();
  if(GetMessageW(&m,NULL,0,0)<=0)break;
  if(searchBox&&(m.hwnd==searchBox||IsChild(searchBox,m.hwnd))){
   if(m.message==WM_KEYDOWN&&GetKeyState(VK_CONTROL)<0&&(m.wParam=='H'||m.wParam=='F'))return m.wParam=='H'?23:20;
   if(IsDialogMessageW(searchBox,&m))continue;
   TranslateMessage(&m);DispatchMessageW(&m);continue;
  }
  if(m.hwnd==win&&m.message==WM_TIMER&&m.wParam==62){KillTimer(win,62);return 90;}
  if(m.message==FIRE)return (int)m.wParam;
  int ctrl=GetKeyState(VK_CONTROL)<0,shift=GetKeyState(VK_SHIFT)<0,alt=GetKeyState(VK_MENU)<0;
  if(m.hwnd==edit&&m.message==WM_MOUSEWHEEL&&ctrl)return GET_WHEEL_DELTA_WPARAM(m.wParam)>0?33:34;
  if(m.message==WM_SYSKEYDOWN&&alt&&m.wParam=='Z')return 30;
  if(m.message==WM_KEYDOWN){
   if(m.hwnd==edit&&!ctrl&&shift&&m.wParam==VK_INSERT)return 14;
   if(ctrl&&!alt)switch(m.wParam){
    case VK_OEM_COMMA:popup(12);continue;
    case 'V':return 14;
    case 'B':case 'I':case 'U':case 'E':case 'R':case 'J':case VK_SPACE:case VK_OEM_4:case VK_OEM_6:continue;
    case 'N':return shift?2:1;case 'O':return 3;case 'S':return shift?5:4;case 'P':return 6;
    case 'F':return 20;case 'H':return 23;case 'W':return 9;case 'T':return 1;case 'L':return 36;case VK_TAB:return shift?38:37;case 'A':return 16;
    case VK_OEM_PLUS:case VK_ADD:return 33;case VK_OEM_MINUS:case VK_SUBTRACT:return 34;case '0':return 35;
   }
   if(ctrl&&m.wParam>='1'&&m.wParam<='9')return 1000+(m.wParam=='9'?total-1:(int)m.wParam-'1');
   if(!ctrl&&!alt&&navigate(m,shift))continue;
   if(m.wParam==VK_F3)return shift?22:21;
   if(m.wParam==VK_F5)return 17;
   if(m.wParam==VK_F10){popup(0);continue;}
  }
  TranslateMessage(&m);DispatchMessageW(&m);
 }
 return -1;
}
