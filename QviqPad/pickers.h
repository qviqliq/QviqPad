// File navigation never changes the process current directory. Explicit
// selection is validated before the existing Blood load/save path runs.
static WCHAR lastFolder[N];
static const WCHAR *filterAt(int index){
 const WCHAR *f=filters;
 for(int i=1;i<index&&*f;i++){f+=wcslen(f)+1;f+=wcslen(f)+1;}
 return *f?f:filters;
}
static int matchesType(const WCHAR *name,const WCHAR *pattern){
 const WCHAR *ext=wcsrchr(name,L'.');
 if(!wcscmp(pattern,L"*.*"))return 1;
 if(!ext)return 0;
 while(*pattern){
  size_t n=wcscspn(pattern,L";");
  if(n==1+wcslen(ext)&&!_wcsnicmp(pattern+1,ext,n-1))return 1;
  pattern+=n;if(*pattern)pattern++;
 }
 return 0;
}
static int absoluteName(const WCHAR *folder,const WCHAR *name,WCHAR *dst){
 if(!*name||!folder||wcslen(name)>=N)return 0;
 WCHAR joined[N];
 if(name[0]=='\\'||name[0]=='/'||name[1]==':')wcscpy_s(joined,N,name);
 else{
  if(!*folder||wcslen(name)+wcslen(folder)+3>=N)return 0;
  swprintf_s(joined,N,L"%s%s%s",folder,folder[wcslen(folder)-1]=='\\'?L"":L"\\",name);
 }
 DWORD n=GetFullPathNameW(joined,N,dst,NULL);
 return n&&n<N;
}
static int folderView(Panel *s,const WCHAR *dir){
 WCHAR target[N],pattern[N];
 if(!absoluteName(s->folder,dir,target)||wcslen(target)>N-4)return 0;
 size_t n=wcslen(target);if(target[n-1]!='\\')wcscat_s(target,N,L"\\");
 swprintf_s(pattern,N,L"%s*",target);
 WIN32_FIND_DATAW entry;
 HANDLE fd=FindFirstFileW(pattern,&entry);
 if(fd==INVALID_HANDLE_VALUE&&GetLastError()!=ERROR_FILE_NOT_FOUND)return 0;
 wcscpy_s(s->folder,N,target);SetDlgItemTextW(s->dlg,INPUT1,target);
 SendDlgItemMessageW(s->dlg,INPUT1,EM_SETSEL,-1,-1);
 SendDlgItemMessageW(s->dlg,INPUT1,EM_SETSEL,(WPARAM)wcslen(target),wcslen(target));
 SendDlgItemMessageW(s->dlg,INPUT1,EM_SCROLLCARET,0,0);
 HWND list=item(s,LISTING);SendMessageW(list,WM_SETREDRAW,FALSE,0);
 SendMessageW(list,LB_RESETCONTENT,0,0);
 const WCHAR *labelText=filterAt(s->filter),*mask=labelText+wcslen(labelText)+1;
 SetDlgItemTextW(s->dlg,DROPDOWN,s->filter==2?L"Текст (*.txt)":labelText);
 if(fd!=INVALID_HANDLE_VALUE){
  do{
   int folder=!!(entry.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY);
   if(!wcscmp(entry.cFileName,L".")||!wcscmp(entry.cFileName,L"..")||
      (entry.dwFileAttributes&(FILE_ATTRIBUTE_HIDDEN|FILE_ATTRIBUTE_SYSTEM)))continue;
   if(!folder&&!matchesType(entry.cFileName,mask))continue;
   int i=(int)SendMessageW(list,LB_ADDSTRING,0,(LPARAM)entry.cFileName);
   if(i>=0)SendMessageW(list,LB_SETITEMDATA,i,folder);
  }while(FindNextFileW(fd,&entry));
  FindClose(fd);
 }
 SendMessageW(list,WM_SETREDRAW,TRUE,0);InvalidateRect(list,NULL,TRUE);
 if(s->kind==OPEN_PANEL)SetDlgItemTextW(s->dlg,INPUT2,L"");
 return 1;
}
static void changeFolder(Panel *s,const WCHAR *name){
 if(!folderView(s,name)){
  SetDlgItemTextW(s->dlg,INPUT1,s->folder);
  notice(s->dlg,L"Не удалось открыть папку. Проверьте путь или откройте её через Проводник.",MB_ICONWARNING);
 }
}
static void createFiles(Panel *s){
 int save=s->kind==SAVE_PANEL;
 s->folder=calloc(N,sizeof(WCHAR));if(!s->folder){EndDialog(s->dlg,USE_SYSTEM);return;}
 s->filter=save?filterIndex(path):1;
 int listHeight=s->height-290;
 actionButton(s,PLACES,16,84,112,44,L"Папки");
 actionButton(s,PARENT_DIR,128,84,44,44,L"Выше");
 inputBox(s,INPUT1,180,88,s->width-248,L"",N-1);
 actionButton(s,GO_DIR,s->width-62,84,44,44,L"Перейти");
 HWND list=listing(s,21,136,s->width-42,listHeight,!save);
 int top=145+listHeight;
 panelLabel(s,22,top,220,L"Имя файла");panelLabel(s,s->width-239,top,205,L"Тип файла");
 HWND name=inputBox(s,INPUT2,22,top+25,s->width-274,save&&*path?filename():L"",N-1);
 actionButton(s,DROPDOWN,s->width-243,top+21,225,45,L"Все файлы");
 actionButton(s,NATIVE_PICKER,8,top+80,144,45,L"Проводник…");
 actionButton(s,IDCANCEL,s->width-279,top+80,113,45,L"Отмена");
 actionButton(s,PRIMARY,s->width-164,top+80,146,45,save?L"Сохранить":L"Открыть");
 s->focus=save?name:list;
 WCHAR start[N]={0};
 if(*path){wcscpy_s(start,N,path);WCHAR *sep=wcsrchr(start,L'\\');if(sep)sep[1]=0;else *start=0;}
 if(!*start&&*lastFolder)wcscpy_s(start,N,lastFolder);
 if(!*start||!folderView(s,start)){
  if(FAILED(SHGetFolderPathW(NULL,CSIDL_PERSONAL,NULL,SHGFP_TYPE_CURRENT,start))||!folderView(s,start)){
   EndDialog(s->dlg,USE_SYSTEM);return;
  }
 }
 if(save)SendMessageW(name,EM_SETSEL,0,-1);
}
static int chooseLocation(Panel *s){
 HMENU m=CreatePopupMenu();
 AppendMenuW(m,0,1,L"Документы");AppendMenuW(m,0,2,L"Рабочий стол");AppendMenuW(m,0,3,L"Загрузки");
 AppendMenuW(m,MF_SEPARATOR,0,NULL);
 DWORD drives=GetLogicalDrives();
 for(int i=0;i<26;i++)if((drives>>i)&1){
  WCHAR drive[]={L'A'+i,':','\\',0};AppendMenuW(m,0,10+i,drive);
 }
 int k=fromButton(s,PLACES,m);if(!k)return 0;
 WCHAR dest[N]={0};
 if(k>=10){dest[0]=L'A'+k-10;wcscat_s(dest,N,L":\\");}
 else if(k==3){
  static const GUID downloads={0x374de290,0x123f,0x4565,{0x91,0x64,0x39,0xc4,0x92,0x5e,0x46,0x7b}};
  PWSTR loc=NULL;
  if(SUCCEEDED(SHGetKnownFolderPath(&downloads,0,NULL,&loc))){wcscpy_s(dest,N,loc);CoTaskMemFree(loc);}
 }else SHGetFolderPathW(NULL,k==1?CSIDL_PERSONAL:CSIDL_DESKTOPDIRECTORY,NULL,SHGFP_TYPE_CURRENT,dest);
 changeFolder(s,dest);return 1;
}
static void pickMultiple(Panel *s,int count){
 HWND list=item(s,LISTING);int indices[MAXT];
 if(count>MAXT-pendingCount||SendMessageW(list,LB_GETSELITEMS,MAXT,(LPARAM)indices)!=count){
  notice(s->dlg,L"Выберите меньше файлов.",MB_ICONWARNING);return;
 }
 WCHAR *buf=calloc(2*N,sizeof(WCHAR));if(!buf)return;
 wcscpy_s(buf,N,s->folder);size_t usedChars=wcslen(buf)+1;
 int ok=1;
 for(int j=0;j<count;j++){
  int k=indices[j];
  if(SendMessageW(list,LB_GETITEMDATA,k,0)||usedChars+MAX_PATH+2>=2*N){ok=0;break;}
  SendMessageW(list,LB_GETTEXT,k,(LPARAM)(buf+usedChars));usedChars+=wcslen(buf+usedChars)+1;
 }
 if(ok)ok=collectFiles(buf);
 free(buf);
 if(ok){wcscpy_s(lastFolder,N,s->folder);EndDialog(s->dlg,IDOK);}
 else notice(s->dlg,L"Выберите только файлы или уменьшите размер группы.",MB_ICONWARNING);
}
static void fileCommand(Panel *s,int id,int event){
 int save=s->kind==SAVE_PANEL;
 HWND list=item(s,LISTING);
 if(id==PARENT_DIR){changeFolder(s,L"..");return;}
 if(id==PLACES){chooseLocation(s);return;}
 if(id==DROPDOWN){
  HMENU m=CreatePopupMenu();const WCHAR *f=filters;
  for(int i=1;*f;i++){
   AppendMenuW(m,i==s->filter?MF_CHECKED:0,i,f);f+=wcslen(f)+1;f+=wcslen(f)+1;
  }
  int k=fromButton(s,id,m);if(k){s->filter=k;changeFolder(s,s->folder);}return;
 }
 if(id==GO_DIR){
  WCHAR dir[N];GetDlgItemTextW(s->dlg,INPUT1,dir,N);changeFolder(s,dir);return;
 }
 int multi=save?0:(int)SendMessageW(list,LB_GETSELCOUNT,0,0);
 if(id==INPUT2&&event==EN_CHANGE&&GetFocus()==item(s,INPUT2)){
  if(!save)SendMessageW(list,LB_SETSEL,FALSE,-1);
  else SendMessageW(list,LB_SETCURSEL,-1,0);
  return;
 }
 int k=(int)SendMessageW(list,LB_GETCURSEL,0,0);
 if(!save&&multi==1)SendMessageW(list,LB_GETSELITEMS,1,(LPARAM)&k);
 if(id==LISTING&&event==LBN_SELCHANGE){
  if(!save&&multi!=1){SetDlgItemTextW(s->dlg,INPUT2,L"");return;}
  if(k>=0&&!SendMessageW(list,LB_GETITEMDATA,k,0)){
   WCHAR selected[MAX_PATH+1];SendMessageW(list,LB_GETTEXT,k,(LPARAM)selected);
   SetDlgItemTextW(s->dlg,INPUT2,selected);
  }else if(!save)SetDlgItemTextW(s->dlg,INPUT2,L"");
  return;
 }
 if(id!=PRIMARY&&!(id==LISTING&&event==LBN_DBLCLK))return;
 WCHAR entered[N];GetDlgItemTextW(s->dlg,INPUT1,entered,N);
 if(id==PRIMARY&&wcscmp(entered,s->folder)){changeFolder(s,entered);return;}
 if(multi>1){pickMultiple(s,multi);return;}
 if(k>=0&&(save||multi==1)&&SendMessageW(list,LB_GETITEMDATA,k,0)==1){
  WCHAR dir[MAX_PATH+1];SendMessageW(list,LB_GETTEXT,k,(LPARAM)dir);changeFolder(s,dir);return;
 }
 WCHAR name[N],full[N];GetDlgItemTextW(s->dlg,INPUT2,name,N);
 if(!*name){SetFocus(item(s,INPUT2));return;}
 if(!absoluteName(s->folder,name,full))goto invalid;
 DWORD attrs=GetFileAttributesW(full);
 if(attrs!=INVALID_FILE_ATTRIBUTES&&(attrs&FILE_ATTRIBUTE_DIRECTORY)){changeFolder(s,full);return;}
 if(save){
  if(wcspbrk(full,L"*?\"<>|")||wcschr(full+min(wcslen(full),2),L':'))goto invalid;
  const WCHAR *part=wcsrchr(full,L'\\');part=part?part+1:full;
  if(!*part||part[wcslen(part)-1]=='.'||part[wcslen(part)-1]==' ')goto invalid;
  if(!wcschr(part,L'.')&&s->filter>1){
   const WCHAR *f=filterAt(s->filter);f+=wcslen(f)+2;
   size_t n=wcscspn(f,L";");if(wcslen(full)+n>=N)goto invalid;
   wcsncat_s(full,N,f,n);attrs=GetFileAttributesW(full);
  }
  if(attrs!=INVALID_FILE_ATTRIBUTES){
   if(attrs&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_READONLY|FILE_ATTRIBUTE_REPARSE_POINT))goto invalid;
   WCHAR q[512];const WCHAR *tail=wcsrchr(full,L'\\');
   swprintf_s(q,512,L"Файл «%.290s» уже существует. Заменить его?",tail?tail+1:full);
   if(notice(s->dlg,q,MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)!=IDYES)return;
  }else if(GetLastError()!=ERROR_FILE_NOT_FOUND)goto invalid;
 }else if(attrs==INVALID_FILE_ATTRIBUTES)goto invalid;
 wcscpy_s(candidate,N,full);wcscpy_s(lastFolder,N,s->folder);EndDialog(s->dlg,IDOK);return;
 invalid:notice(s->dlg,save?L"Проверьте имя файла и доступность папки.":L"Файл не найден. Проверьте имя или выберите другой файл.",MB_ICONWARNING);
}
static void createPrint(Panel *s){
 panelLabel(s,22,87,320,L"Принтер");
 HWND list=listing(s,22,112,426,151,0);s->focus=list;
 DWORD bytes=0,count=0,flags=PRINTER_ENUM_LOCAL|PRINTER_ENUM_CONNECTIONS;
 EnumPrintersW(flags,NULL,4,NULL,0,&bytes,&count);
 BYTE *buf=bytes?malloc(bytes):NULL;
 if(buf&&EnumPrintersW(flags,NULL,4,buf,bytes,&bytes,&count)){
  PRINTER_INFO_4W *rows=(PRINTER_INFO_4W*)buf;
  for(DWORD i=0;i<count;i++)if(wcslen(rows[i].pPrinterName)<1024)SendMessageW(list,LB_ADDSTRING,0,(LPARAM)rows[i].pPrinterName);
 }
 free(buf);
 WCHAR def[1024];DWORD cap=ARRAYSIZE(def);
 if(!GetDefaultPrinterW(def,&cap)||SendMessageW(list,LB_SELECTSTRING,-1,(LPARAM)def)==LB_ERR)
  SendMessageW(list,LB_SETCURSEL,0,0);
 panelLabel(s,22,285,112,L"Копии");
 inputBox(s,INPUT1,107,276,80,L"1",2);
 actionButton(s,NATIVE_PICKER,6,325,198,45,L"Системный диалог…");
 actionButton(s,IDCANCEL,211,325,105,45,L"Отмена");
 actionButton(s,PRIMARY,317,325,135,45,L"Печать");
}
static void printCommand(Panel *s,int id){
 if(id!=PRIMARY)return;
 int n=GetDlgItemInt(s->dlg,INPUT1,NULL,FALSE);
 if(n<1||n>99){notice(s->dlg,L"Укажите от 1 до 99 копий.",MB_ICONWARNING);return;}
 HWND list=item(s,LISTING);
 int sel=(int)SendMessageW(list,LB_GETCURSEL,0,0);
 if(sel<0){notice(s->dlg,L"Выберите принтер или откройте системный диалог.",MB_ICONWARNING);return;}
 WCHAR name[1024];SendMessageW(list,LB_GETTEXT,sel,(LPARAM)name);
 s->printer=CreateDCW(L"WINSPOOL",name,NULL,NULL);
 if(!s->printer){notice(s->dlg,L"Принтер недоступен. Выберите другое устройство.",MB_ICONWARNING);return;}
 s->copies=n;EndDialog(s->dlg,IDOK);
}
