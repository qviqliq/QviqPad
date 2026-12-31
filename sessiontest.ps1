$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$folder=Join-Path $pwd ('sessionqa-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $folder|Out-Null
Copy-Item QviqPad/*.blood,QviqPad/*.h,sessiontest.h $folder
$c="#define QPAD_TEST_SESSION 1"+[char]10+[IO.File]::ReadAllText("$pwd\QviqPad\win32.c")
$c=$c.Replace('int bp_ask(','static int testConflicts,notices,saveAs,writeErrors;int bp_ask(').Replace('WCHAR msg[2048];','if(flags==308){testConflicts++;return IDNO;}if(flags==48&&saveAs==2){writeErrors++;return IDOK;}ExitProcess(150); WCHAR msg[2048];')
$c=$c.Replace('#include "prompt.h"','static int chooseLeave(int allowDraft);'+[char]10+'#include "prompt.h"')
$c=$c.Replace(' TASKDIALOG_BUTTON buttonsList[3];',' ExitProcess(156);TASKDIALOG_BUTTON buttonsList[3];')
$probe=[IO.File]::ReadAllText("$folder\prompt.h").Replace('  SetFocus(save);',@'
  SetFocus(save);
  if(!wcsstr(caption,page->name)||!GetDlgItem(dlg,IDNO)||!GetDlgItem(dlg,IDCANCEL)||
     !GetDlgItem(dlg,PROMPT_X)||!!GetDlgItem(dlg,100)!=s->draft)ExitProcess(155);
  int answer=chooseLeave(s->draft);
  if(answer==-1)answer=100;
  SendMessageW(GetDlgItem(dlg,answer),BM_CLICK,0,0);
  return TRUE;
'@)
[IO.File]::WriteAllText("$folder\prompt.h",$probe)
$c=$c.Replace('int pick=pickFile(save);','if(save){saveAs++;if(saveAs==1)return 0;GetFullPathNameW(saveAs==2?L"no-such-folder\\file.txt":L"new-file.txt",N,candidate,NULL);return 1;}int pick=pickFile(save);')
$c=$c.Replace('ShowWindow(win,SW_SHOWNORMAL)','ShowWindow(win,SW_HIDE)').Replace('int bp_next(void){',@'
#include "sessiontest.h"
static int runRealMessages(void);
int bp_next(void){
 int cmd=runSessionScenario();
 if(cmd==7000){
  PostMessageW(win,WM_SYSCOMMAND,SC_CLOSE,0);
  int action=runRealMessages();
  if(action!=7)ExitProcess(152);
  return action;
 }
 return cmd;
}
static int runRealMessages(void){
'@)
Set-Location $folder
$h=[IO.File]::ReadAllText("$pwd\session.h").Replace('if(externalChanges)notice','if(0)notice').Replace('notice(win,disabled?', 'ExitProcess(151);notice(win,disabled?')
[IO.File]::WriteAllText("$pwd\session.h",$h)
[IO.File]::WriteAllText("$pwd\win32.c",$c)
[IO.File]::WriteAllText("$pwd\clean.txt","Clean")
[IO.File]::WriteAllText("$pwd\extra.txt","Extra file")
[IO.File]::WriteAllText("$pwd\первая.txt","Текст"+[Environment]::NewLine+"номер"+[char]10+"три")
blood build --release -o sessiontest.exe
if($LASTEXITCODE){throw 'session build failed'}
& "$PSScriptRoot/QviqPad/build.ps1" -EmbedOnly "$folder\sessiontest.exe"
Set-Location $folder
function Invoke-QviqSessionTest([int]$scenario,[string]$argument=""){
 $env:QVIQ_SCENARIO=$scenario
 $opts=@{FilePath="$pwd\sessiontest.exe";PassThru=$true;WindowStyle='Hidden';WorkingDirectory="$pwd"}
 if($argument){$opts['ArgumentList']=$argument}
 $p=Start-Process @opts
 if(!$p.WaitForExit(12000)){$p.Kill();throw "timeout $scenario"}
 if($p.ExitCode -ne $(if($scenario -eq 3){42}else{0})){throw "scenario $scenario exit $($p.ExitCode) in $pwd"}
 Write-Host "OK scenario $scenario"
}
Invoke-QviqSessionTest 1 'первая.txt'
$data=[IO.File]::ReadAllBytes("$pwd\test-storage\window-0001.db")
if([Text.Encoding]::Unicode.GetString($data).Contains("Секретный черновик")){throw 'plaintext'}
[IO.File]::WriteAllText("$pwd\первая.txt","Version changed externally")
[IO.File]::WriteAllText("$pwd\clean.txt","Updated on disk")
Invoke-QviqSessionTest 2
if([IO.File]::ReadAllText("$pwd\первая.txt") -ne "Version changed externally"){throw 'overwritten'}
Invoke-QviqSessionTest 3
Invoke-QviqSessionTest 4 'extra.txt'
Invoke-QviqSessionTest 5
Invoke-QviqSessionTest 6 '--new-window'
Invoke-QviqSessionTest 7 '--resume-window=2'
Invoke-QviqSessionTest 8
Invoke-QviqSessionTest 9
Invoke-QviqSessionTest 10
Invoke-QviqSessionTest 11 'extra.txt'
Remove-Item -LiteralPath "$pwd\extra.txt"
Invoke-QviqSessionTest 12
$src="First"+[Environment]::NewLine+"Second"+[char]10
[IO.File]::WriteAllText("$pwd\mixed.txt",$src)
Invoke-QviqSessionTest 13 'mixed.txt'
if([IO.File]::ReadAllText("$pwd\mixed.txt") -ne $src){throw 'autosave changed the original'}
Invoke-QviqSessionTest 14
if([IO.File]::ReadAllText("$pwd\mixed.txt") -ne ($src+"Третья")){throw 'manual save failed'}
Invoke-QviqSessionTest 15
Invoke-QviqSessionTest 16
Invoke-QviqSessionTest 17
if([IO.File]::ReadAllText("$pwd\new-file.txt") -ne "Новый файл"){throw 'Save As on close failed'}
Invoke-QviqSessionTest 18
Invoke-QviqSessionTest 19 'new-file.txt'
if([IO.File]::ReadAllText("$pwd\new-file.txt") -ne "Новый файл!"){throw 'save existing file on close failed'}
Invoke-QviqSessionTest 20
Invoke-QviqSessionTest 21 'new-file.txt'
if([IO.File]::ReadAllText("$pwd\new-file.txt") -ne "Новый файл!"){throw 'discard changed the original'}
Invoke-QviqSessionTest 22
if((Get-ChildItem -File test-storage).Count){throw 'Explicit closure did not discard session'}
Remove-Item Env:\QVIQ_SCENARIO
Write-Host "OK session recovery, disk safety and explicit discard"
