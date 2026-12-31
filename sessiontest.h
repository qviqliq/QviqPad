// Drives the application event loop in a separate QA build and data directory.
static void checkSession(int result,int err){if(!result)ExitProcess(err);}
static int matchesText(const WCHAR *s){
 WCHAR text[300]={0};int n=bp_get((char*)text,sizeof(text));
 return n==(int)wcslen(s)*2&&!wcscmp(s,text);
}
static int chooseLeave(int allowDraft){
 WCHAR choice[32];GetEnvironmentVariableW(L"QVIQ_SCENARIO",choice,32);
 int test=_wtoi(choice);notices++;
 if(test==9)return -1;
 if(test==11||test==14||test==15||test==20||test==22)ExitProcess(157);
 if(test==16){
  checkSession(allowDraft,158);
  if(notices==2)return IDCANCEL;
  return active==1?IDNO:100;
 }
 if(test==17||test==19)return IDYES;
 if(test==21)return IDNO;
 return allowDraft?100:IDNO;
}
static int runSessionScenario(void){
 static int step=0;
 WCHAR choice[32];GetEnvironmentVariableW(L"QVIQ_SCENARIO",choice,32);
 int test=_wtoi(choice),i=step++;
 checkSession(!sessionError&&!disabled&&!!db,110);
 if(test==1){
  if(i==0){
   checkSession(total==1&&*path&&matchesText(L"Текст\rномер\rтри"),111);
   send(EM_SETSEL,-1,-1);send(EM_REPLACESEL,TRUE,L" дописано");
   checkSession(page->changed&&page->needsWrite,112);
   return 1;
  }
  if(i==1){
   checkSession(total==2&&active==1,113);
   send(EM_REPLACESEL,TRUE,L"Секретный черновик 🐧\rСтрока 2");
   bp_action(3002);send(EM_SETSEL,3,8);return 44;
  }
  if(i==2){GetFullPathNameW(L"clean.txt",N,candidate,NULL);return 8;}
  if(i==3){checkSession(active==2&&matchesText(L"Clean"),114);return 1001;}
  checkSession(total==3&&active==1&&encoding==4&&page->changed,115);
  send(EM_SETSEL,3,8);return 7;
 }
 if(test==2){
  if(i==0){
   checkSession(loaded==3&&total==3&&active==1&&externalChanges==1,116);
   checkSession(page->mode==2&&language()==2,153);
   checkSession(encoding==4&&page->changed&&!*path&&matchesText(L"Секретный черновик 🐧\rСтрока 2"),117);
   CHARRANGE cr;send(EM_EXGETSEL,0,&cr);checkSession(cr.cpMin==3&&cr.cpMax==8,118);
   return 1000;
  }
  if(i==1){
   checkSession(*path&&matchesText(L"Текст\rномер\rтри дописано")&&page->changed,119);
   checkSession(page->styleCount==2&&page->styles[0]==0&&page->styles[1]==1,120);
   return 4;
  }
  if(i==2){checkSession(testConflicts==1&&page->changed,121);return 1002;}
  if(i==3){checkSession(matchesText(L"Updated on disk")&&!page->changed,122);return 9;}
  checkSession(total==2&&active==1,123);return 7;
 }
 if(test==3){
  if(i==0){checkSession(total==2&&active==1,124);return 1;}
  if(i==1){send(EM_REPLACESEL,TRUE,L"Третий документ");return 1001;}
  checkSession(active==1&&total==3,142);
  send(EM_SETSEL,-1,-1);send(EM_REPLACESEL,TRUE,L" + авария");
  checkSession(autosavePending,125);
  DWORD start=GetTickCount();
  while(GetTickCount()-start<3000){
   MSG m;
   while(PeekMessageW(&m,NULL,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}
   if(!page->needsWrite&&!sessionError)ExitProcess(42);
   Sleep(10);
  }
  ExitProcess(126);
 }
 if(test==4){
  if(!i){
   checkSession(active==1&&total==3&&matchesText(L"Секретный черновик 🐧\rСтрока 2 + авария"),127);
   checkSession(pendingCount==1,128);return 1002;
  }
  if(i==1){checkSession(matchesText(L"Третий документ")&&page->changed,143);return 9;}
  if(i==2)return nextFile();
  if(i==3){checkSession(active==2&&total==3&&matchesText(L"Extra file"),129);return 9;}
  if(i==4){checkSession(total==2&&active==1,130);return 9;}
  if(i==5){checkSession(total==1&&active==0,131);return 9;}
  ExitProcess(132);
 }
 if(test==5){
  checkSession(total==1&&active==0&&!length()&&!*path&&!page->changed,133);
  send(EM_REPLACESEL,TRUE,L"независимое окно");return 7;
 }
 if(test==6){
  checkSession(savedSlot==2&&total==1&&length()==0,134);
  send(EM_REPLACESEL,TRUE,L"второй сеанс");return 7;
 }
 if(test==7){
  checkSession(savedSlot==2&&matchesText(L"второй сеанс"),135);return 9;
 }
 if(test==8){
  checkSession(savedSlot==1&&matchesText(L"независимое окно"),136);return 9;
 }
 if(test==9){
  if(i==0){
   checkSession(loaded==0,137);
   send(EM_REPLACESEL,TRUE,L"Сразу закрыть! 🚀");return 7000;
  }
 }
 if(test==10){
  checkSession(loaded==1&&page->changed&&matchesText(L"Сразу закрыть! 🚀"),138);return 9;
 }
 if(test==11){
  if(i==0){checkSession(*path&&!page->changed,139);return 7;}
 }
 if(test==12){
  checkSession(total==1&&matchesText(L"Extra file")&&page->changed&&externalChanges==1,140);return 9;
 }
 if(test==13){
  if(i==0){checkSession(matchesText(L"First\rSecond\r"),144);
   send(EM_SETSEL,-1,-1);send(EM_REPLACESEL,TRUE,L"Третья");return 33;}
  checkSession(zoom==110,145);return 7;
 }
 if(test==14){
  if(!i){checkSession(zoom==110&&matchesText(L"First\rSecond\rТретья")&&page->changed&&*path,146);return 4;}
  checkSession(!page->changed&&!testConflicts,147);return 7;
 }
 if(test==15){
  checkSession(!page->changed&&matchesText(L"First\rSecond\rТретья"),148);return 9;
 }
 if(test==16){
  if(!i){send(EM_REPLACESEL,TRUE,L"Новый файл");return 1;}
  if(i==1){send(EM_REPLACESEL,TRUE,L"Второй");return 7000;}
  if(i==2){checkSession(notices==2&&total==2&&active==0&&matchesText(L"Новый файл"),159);return 1001;}
  checkSession(i==3&&matchesText(L"Второй")&&page->changed,160);return 7;
 }
 if(test==17){
  checkSession(i<3&&total==1&&matchesText(L"Новый файл")&&page->changed&&!*path,161);
  checkSession(notices==i&&saveAs==i&&writeErrors==(i==2),162);
  return 7000;
 }
 if(test==18){
  checkSession(total==1&&*path&&matchesText(L"Новый файл")&&!page->changed,163);return 9;
 }
 if(test==19||test==21){
  checkSession(!i&&*path&&!page->changed,164);
  send(EM_SETSEL,-1,-1);send(EM_REPLACESEL,TRUE,L"!");return 7;
 }
 if(test==20){checkSession(!page->changed&&matchesText(L"Новый файл!"),165);return 9;}
 if(test==22){checkSession(!loaded&&!length()&&!page->changed,166);return 9;}
 ExitProcess(141);
 return -1;
}
