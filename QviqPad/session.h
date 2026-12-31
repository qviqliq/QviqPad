// Windows session storage. One independent database per window. A new revision
// commits its changed buffers and the complete tab order in the same transaction.
// Neither autosave nor session recovery calls the command that saves user files.
#define VERSION_TAG 0x51505331
#define SLOT_LIMIT 1024
typedef struct {
 DWORD version,count,selected,magnification;
 struct { CHARRANGE range; POINT scroll; } where[MAXT];
} WindowState;
typedef struct {
 DWORD version,number,modified,charset,eol,pathUnits,textUnits,breaks;
 WIN32_FILE_ATTRIBUTE_DATA original;
} Draft;
static sqlite3 *db;
static HANDLE guard=INVALID_HANDLE_VALUE;
static WCHAR directory[N],database[N],launchFile[N];
static int savedSlot,loaded,disabled,damaged,hydrating,emptySession,externalChanges;
static WindowState previous;
static int sqlRun(const char *sql){
 return db&&sqlite3_exec(db,sql,NULL,NULL,NULL)==SQLITE_OK;
}
static int storeBlob(int slot,void *src,DWORD lengthBytes){
 DATA_BLOB in={lengthBytes,(BYTE*)src},out={0};
 if(!CryptProtectData(&in,L"QviqPad",NULL,NULL,NULL,CRYPTPROTECT_UI_FORBIDDEN,&out))return 0;
 sqlite3_stmt *stmt=NULL;
 int ok=sqlite3_prepare_v2(db,"INSERT OR REPLACE INTO buffers(id,data) VALUES(?,?)",-1,&stmt,NULL)==SQLITE_OK
  && sqlite3_bind_int(stmt,1,slot)==SQLITE_OK
  && sqlite3_bind_blob(stmt,2,out.pbData,(int)out.cbData,SQLITE_STATIC)==SQLITE_OK
  && sqlite3_step(stmt)==SQLITE_DONE;
 sqlite3_finalize(stmt);LocalFree(out.pbData);return ok;
}
static int readBlob(int slot,DATA_BLOB *out){
 sqlite3_stmt *stmt=NULL;
 int result=-1;
 if(sqlite3_prepare_v2(db,"SELECT data FROM buffers WHERE id=?",-1,&stmt,NULL)==SQLITE_OK&&sqlite3_bind_int(stmt,1,slot)==SQLITE_OK){
  int step=sqlite3_step(stmt);
  if(step==SQLITE_DONE)result=0;
  if(step==SQLITE_ROW){
   DATA_BLOB enc={(DWORD)sqlite3_column_bytes(stmt,0),(BYTE*)sqlite3_column_blob(stmt,0)};
   if(enc.cbData&&enc.pbData&&CryptUnprotectData(&enc,NULL,NULL,NULL,NULL,CRYPTPROTECT_UI_FORBIDDEN,out))result=1;
  }
 }
 sqlite3_finalize(stmt);return result;
}
static void forgetBlob(DATA_BLOB *blob){
 if(blob->pbData){SecureZeroMemory(blob->pbData,blob->cbData);LocalFree(blob->pbData);blob->pbData=NULL;}
}
static void releaseStore(void){
 if(db){sqlite3_close(db);db=NULL;}
 if(emptySession&&*database)DeleteFileW(database);
 if(guard!=INVALID_HANDLE_VALUE){CloseHandle(guard);guard=INVALID_HANDLE_VALUE;}
 savedSlot=0;emptySession=0;*database=0;
}
static int claim(int number,int onlyNew){
 WCHAR lock[N];
 swprintf_s(database,N,L"%s\\window-%04d.db",directory,number);
 swprintf_s(lock,N,L"%s\\window-%04d.lock",directory,number);
 if(onlyNew&&GetFileAttributesW(database)!=INVALID_FILE_ATTRIBUTES)return 0;
 guard=CreateFileW(lock,GENERIC_READ|GENERIC_WRITE|DELETE,0,NULL,OPEN_ALWAYS,FILE_FLAG_DELETE_ON_CLOSE,NULL);
 if(guard==INVALID_HANDLE_VALUE)return 0;
 if(onlyNew&&GetFileAttributesW(database)!=INVALID_FILE_ATTRIBUTES){releaseStore();return 0;}
 savedSlot=number;
 if(sqlite3_open16(database,&db)!=SQLITE_OK){releaseStore();return -1;}
 sqlite3_busy_timeout(db,700);
 sqlite3_limit(db,SQLITE_LIMIT_LENGTH,128*1024*1024);
 if(!sqlRun("PRAGMA trusted_schema=OFF;PRAGMA synchronous=FULL;PRAGMA secure_delete=ON;"
            "CREATE TABLE IF NOT EXISTS buffers(id INTEGER PRIMARY KEY,data BLOB NOT NULL);")){
  releaseStore();return -1;
 }
 return 1;
}
static int freshStore(void){
 for(int i=1;i<=SLOT_LIMIT;i++)if(claim(i,1))return db!=NULL;
 return 0;
}
static int beginStore(void){
#ifdef QPAD_NO_SESSION
 disabled=1;return 0;
#endif
#ifdef QPAD_TEST_SESSION
 if(!GetCurrentDirectoryW(N,directory))return -1;
 wcscat_s(directory,N,L"\\test-storage");
#else
 if(FAILED(SHGetFolderPathW(NULL,CSIDL_LOCAL_APPDATA,NULL,SHGFP_TYPE_CURRENT,directory)))return -1;
 wcscat_s(directory,N,L"\\QviqPad");CreateDirectoryW(directory,NULL);
 wcscat_s(directory,N,L"\\Sessions");
#endif
 if(!CreateDirectoryW(directory,NULL)&&GetLastError()!=ERROR_ALREADY_EXISTS)return -1;
 if(newWindow)return freshStore()?0:-1;
 // The first instance opens any other saved window exactly once. Exclusive
 // file handles prevent overlapping launches from sharing the same store.
 int slots[SLOT_LIMIT]={0},found=0;
 WIN32_FIND_DATAW data;
 WCHAR mask[N];swprintf_s(mask,N,L"%s\\window-????.db",directory);
 HANDLE it=FindFirstFileW(mask,&data);
 if(it!=INVALID_HANDLE_VALUE){
  do{
   int n=_wtoi(data.cFileName+7);
   if(n>0&&n<=SLOT_LIMIT&&!(data.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY))slots[n-1]=1;
  }while(FindNextFileW(it,&data));
  FindClose(it);
 }
 if(requestedSlot>0){
  if(requestedSlot>SLOT_LIMIT||!slots[requestedSlot-1])return -2;
  int rc=claim(requestedSlot,0);if(!rc)return -2;if(rc<0)return -1;
 }else{
  int skipChildren=0;
  for(int i=0;i<SLOT_LIMIT;i++)if(slots[i]){
   int rc=claim(i+1,0);if(rc<0)return -1;
   if(rc==1){found=i+1;break;}
   skipChildren=1;
  }
  if(!found)return freshStore()?0:-1;
#ifndef QPAD_TEST_SESSION
  if(!skipChildren){
   WCHAR self[N];GetModuleFileNameW(NULL,self,N);
   for(int i=found;i<SLOT_LIMIT;i++)if(slots[i]){
    WCHAR args[80];swprintf_s(args,80,L"--resume-window=%d",i+1);
    ShellExecuteW(win,L"open",self,args,NULL,SW_SHOWNOACTIVATE);
   }
  }
#endif
 }
 DATA_BLOB meta={0};int exists=readBlob(0,&meta);
 if(exists==0)return 0;
 if(exists<0||meta.cbData!=sizeof(previous)){forgetBlob(&meta);return -1;}
 memcpy(&previous,meta.pbData,sizeof(previous));forgetBlob(&meta);
 if(previous.version!=VERSION_TAG||previous.count>MAXT||previous.selected>=previous.count||
   previous.magnification<20||previous.magnification>500)return -1;
 zoom=previous.magnification;
 if(*candidate)wcscpy_s(launchFile,N,candidate);
 return previous.count;
}
static int storeSheet(int number,Sheet *s){
 if(!s->metaOK||!s->view)return 0;
 GETTEXTLENGTHEX size={GTL_NUMCHARS|GTL_PRECISE,1200};
 int chars=(int)SendMessageW(s->view,EM_GETTEXTLENGTHEX,(WPARAM)&size,0);
 if(chars<0||chars>MAXCHARS)return 0;
 int fileLen=(int)wcslen(s->file);
 DWORD bytes=sizeof(Draft)+2*(fileLen+1+chars+1)+s->styleCount+(s->mode!=0);
 Draft *d=calloc(1,bytes);if(!d)return 0;
 d->version=VERSION_TAG;d->number=s->serial;d->modified=!!s->changed;
 d->charset=s->charset;d->eol=s->lineMode;d->original=s->last;
 d->pathUnits=fileLen;d->textUnits=chars;d->breaks=s->styleCount;
 WCHAR *file=(WCHAR*)(d+1),*text=file+fileLen+1;
 memcpy(file,s->file,2*(fileLen+1));
 GETTEXTEX g={(DWORD)(2*(chars+1)),GT_DEFAULT,1200,NULL,NULL};
 int n=(int)SendMessageW(s->view,EM_GETTEXTEX,(WPARAM)&g,(LPARAM)text);
 if(s->mode)((BYTE*)d)[bytes-1]=(BYTE)s->mode;
 if(s->styleCount)memcpy(text+chars+1,s->styles,s->styleCount);
 int ok=n==chars&&storeBlob(number,d,bytes);
 SecureZeroMemory(d,bytes);free(d);return ok;
}
static void scheduleDraft(void){
 if(!page||restoring||disabled)return;
 page->needsWrite=1;
 if(!autosavePending)autosavePending=!!SetTimer(win,61,850,NULL);
}
// Autosave always includes every tab. Only the final window-close transaction
// filters discarded documents. Cancel or rollback leaves all buffers live.
static int checkpoint(int mode){
 if(disabled)return 0;
 if(restoring||!db||hydrating)return 0;
 hydrating=1;KillTimer(win,61);autosavePending=0;
 Sheet *keep[MAXT];int count=0,selected=0;
 for(int i=0;i<total&&mode!=1;i++){
  if(mode==2&&sheets[i]->discardOnExit)continue;
  if(i<=active)selected=count;
  keep[count++]=sheets[i];
 }
 int empty=count==0;
 WindowState now={0};now.version=VERSION_TAG;now.count=count;now.selected=selected;now.magnification=zoom;
 int touched=0,ok=1;
 for(int i=0;i<count;i++){
  Sheet *s=keep[i];
  SendMessageW(s->view,EM_EXGETSEL,0,(LPARAM)&now.where[i].range);
  SendMessageW(s->view,EM_GETSCROLLPOS,0,(LPARAM)&now.where[i].scroll);
  if(s->needsWrite||s->storedAt!=i+1)touched=1;
 }
 if(!empty&&!touched&&!memcmp(&now,&previous,sizeof(now))){hydrating=0;return 1;}
 ok=sqlRun("BEGIN IMMEDIATE");
 if(empty){
  if(ok)ok=sqlRun("DELETE FROM buffers");
 }else{
  for(int i=0;i<count&&ok;i++)if(keep[i]->needsWrite||keep[i]->storedAt!=i+1)
    ok=storeSheet(i+1,keep[i]);
  if(ok&&previous.count!=(DWORD)count){
   char sql[80];sprintf_s(sql,80,"DELETE FROM buffers WHERE id>%d",count);
   ok=sqlRun(sql);
  }
  if(ok)ok=storeBlob(0,&now,sizeof(now));
 }
 if(ok)ok=sqlRun("COMMIT");
 if(!ok)sqlRun("ROLLBACK");
 if(ok){
  emptySession=empty;
  previous=now;
  for(int i=0;i<count;i++){keep[i]->storedAt=i+1;keep[i]->needsWrite=0;}
 }else if(!empty){autosavePending=!!SetTimer(win,61,4000,NULL);}
 sessionError=!ok;hydrating=0;status();return ok;
}
static int restoreOne(void){
 DATA_BLOB raw={0};
 if(loaded>=(int)previous.count||readBlob(loaded+1,&raw)!=1)return -1;
 int result=-1;
 if(raw.cbData<sizeof(Draft))goto done;
 Draft *d=(Draft*)raw.pbData;
 if(d->version!=VERSION_TAG||!d->number||d->number>1000000000||d->modified>1||
    d->pathUnits>=N||d->textUnits>MAXCHARS||d->breaks>MAXCHARS||d->charset>4||d->eol>2)goto done;
 DWORD baseSize=sizeof(Draft)+2*(d->pathUnits+1+d->textUnits+1)+d->breaks;
 if(raw.cbData!=baseSize&&raw.cbData!=baseSize+1)goto done;
 int mode=raw.cbData>baseSize?raw.pbData[baseSize]:0;
 if(mode>=LANGUAGE_COUNT)mode=0;
 WCHAR *file=(WCHAR*)(d+1),*text=file+d->pathUnits+1;
 BYTE *styles=(BYTE*)(text+d->textUnits+1);
 if(file[d->pathUnits]||text[d->textUnits]||wcslen(file)!=d->pathUnits||wcslen(text)!=d->textUnits)goto done;
 for(DWORD j=0;j<d->breaks;j++)if(styles[j]>2)goto done;
 BYTE *copy=NULL;
 if(d->breaks){copy=malloc(d->breaks);if(!copy)goto done;memcpy(copy,styles,d->breaks);}
 if(!bp_set((const char*)text,2*(d->textUnits+1))){free(copy);goto done;}
 page->mode=mode;
 free(page->styles);page->styles=copy;page->styleCount=d->breaks;
 page->metaOK=1;page->charset=d->charset;page->lineMode=d->eol;
 page->serial=d->number;serial=max(serial,(int)d->number);
 wcscpy_s(path,N,file);stamp=d->original;
 send(EM_SETZOOM,zoom,100);page->scaled=zoom;
 result=1;
 int edited=d->modified;
 if(*path&&conflict()){
  // Never update the original file stamp for an unsaved draft.
  DWORD attrs=GetFileAttributesW(path);
  if(!edited&&attrs!=INVALID_FILE_ATTRIBUTES&&!(attrs&FILE_ATTRIBUTE_DIRECTORY))result=2;
  else externalChanges++;
  edited=1;
 }
 send(EM_SETMODIFY,edited,0);extra=edited;dirty=-1;syncTitle();
 page->needsWrite=(edited!=(int)d->modified);page->storedAt=loaded+1;
 done:forgetBlob(&raw);return result;
}
void bp_read_endings(BYTE *dst,size_t n){
 if(n&&n==(size_t)page->styleCount)memcpy(dst,page->styles,n);
}
void bp_remember(int enc,int eol,const BYTE *styles,size_t n){
 if(disabled)return;
 if(!page->metaOK||page->styleCount!=(int)n){
  BYTE *copy=NULL;
  if(n){
   copy=malloc(n);
   if(!copy){page->metaOK=0;page->needsWrite=1;return;}
   memcpy(copy,styles,n);
  }
  free(page->styles);page->styles=copy;page->styleCount=(int)n;page->needsWrite=1;
 }
 if(enc!=page->charset||eol!=page->lineMode)page->needsWrite=1;
 page->charset=enc;page->lineMode=eol;page->metaOK=1;
}
static int ensureCheckpoint(int drop){
 if(disabled)return -1;
 for(;;){
  if(checkpoint(drop))return 1;
  int a=notice(win,L"Не удалось записать сеанс. Проверьте свободное место. Чтобы сохранить документы вручную, нажмите «Отмена» и используйте Ctrl+S.",MB_RETRYCANCEL|MB_ICONWARNING);
  if(a!=IDRETRY)return 0;
 }
}
int bp_session(int op){
 switch(op){
 case 0:{
  int count=beginStore();
  if(count==-2)return -2;
  if(count<0){damaged=1;return 0;}
  return count;
 }
 case 1:{int result=restoreOne();if(result<0)damaged=1;return result;}
 case 2:return page->charset+10*page->lineMode+100*page->changed;
 case 3:return page->styleCount;
 case 4:
  send(EM_EXSETSEL,0,&previous.where[loaded].range);
  send(EM_SETSCROLLPOS,0,&previous.where[loaded].scroll);loaded++;return 1;
 case 5:
  if(loaded<(int)previous.count)damaged=1;
  if(damaged){
   // Never overwrite a database that could not be fully restored.
   releaseStore();
   ZeroMemory(&previous,sizeof(previous));
   if(!*directory||!freshStore()){disabled=1;sessionError=1;}
   notice(win,disabled?L"Хранилище сеансов недоступно. При закрытии сохраните документы вручную.":L"Не все вкладки удалось восстановить. Исходный сеанс оставлен без изменений. Новые черновики будут записаны отдельно.",MB_ICONWARNING);
  }
  if(loaded>0)activate(min(total-1,(int)previous.selected));
  if(*launchFile)queueFile(launchFile);
  if(externalChanges)notice(win,L"На диске изменились или исчезли файлы. Восстановленные черновики оставлены во вкладках. Перед перезаписью редактор запросит подтверждение.",MB_ICONINFORMATION);
  restoring=0;return 1;
 case 6:if(!disabled)checkpoint(0);return 1;
 case 7:return disabled?1:ensureCheckpoint(2);
 case 8:return disabled?1:ensureCheckpoint(1);
 case 9:releaseStore();return 1;
 case 10:
  for(int i=0;i<total;i++)sheets[i]->discardOnExit=0;
  return !disabled;
 case 11:page->discardOnExit=1;return 1;
 }
 return 0;
}
