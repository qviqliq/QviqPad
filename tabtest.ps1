$ErrorActionPreference="Stop"
Set-Location $PSScriptRoot
New-Item -ItemType Directory -Force tabqa | Out-Null
Copy-Item QviqPad/*.blood,QviqPad/*.h,tabtest.h tabqa -Force
$c="#define QPAD_NO_SESSION 1`n"+[IO.File]::ReadAllText("$pwd\QviqPad\win32.c")
$c=$c.Replace('int bp_ask(','static int answers;int bp_ask(').Replace('WCHAR msg[2048];','ExitProcess(68); WCHAR msg[2048];')
$c=$c.Replace('int bp_leave(int allowDraft){','int bp_leave(int allowDraft){answers++;return answers==2?IDCANCEL:IDNO;')
$c=$c.Replace('ShowWindow(win,SW_SHOWNORMAL)','ShowWindow(win,SW_HIDE)').Replace('int bp_next(void){',@'
#include "tabtest.h"
int bp_next(void){
 WCHAR task[40]={0};GetEnvironmentVariableW(L"QVIQ_PREVIEW",task,40);
 if(!wcscmp(task,L"glass-save")||!wcscmp(task,L"glass-restore"))return glassTest(task[6]=='r');
 if(*task)return codePreview();
 return scenario();
'@)
$key='QviqPadTest-'+[guid]::NewGuid().ToString('N')
$c=$c.Replace('Software\\QviqPad\\Preferences','Software\\'+$key)
if(!$c.Contains($key)){throw 'test key missing'}
Set-Location tabqa
$menus=[IO.File]::ReadAllText("$pwd\menus.h").Replace('SW_SHOWNOACTIVATE','SW_HIDE').Replace('if(!GetActiveWindow())break;', 'if(!IsWindow(owner))break;')
[IO.File]::WriteAllText("$pwd\menus.h",$menus)
$panels=[IO.File]::ReadAllText("$pwd\panels.h").Replace('  buildPanel(s);','  buildPanel(s);extern void reviewPanel(Panel*);reviewPanel(s);return TRUE;').Replace('ShowWindow(h,SW_SHOWNORMAL)','ShowWindow(h,SW_HIDE)')
[IO.File]::WriteAllText("$pwd\panels.h",$panels)
New-Item -ItemType Directory -Force -Path 'Samples','Samples/Проекты'|Out-Null
foreach($name in 'notes.txt','main.py','index.html','guide.md','config.json','Задачи.txt'){[IO.File]::WriteAllText("$pwd\Samples\$name","Sample")}
$probe=[IO.File]::ReadAllText("$pwd\prompt.h").Replace('  SetFocus(save);',@'
  SetFocus(save);
  extern void reviewPrompt(HWND,Prompt*);
  reviewPrompt(dlg,s);
  return TRUE;
'@)
[IO.File]::WriteAllText("$pwd\prompt.h",$probe)
[IO.File]::WriteAllText("$pwd\win32.c",$c)
[IO.File]::WriteAllText("$pwd\первая.txt","ABC")
[IO.File]::WriteAllText("$pwd\вторая.py","#123")
[IO.File]::WriteAllText("$pwd\третья.md","12345")
blood build -o test.exe
if($LASTEXITCODE){throw "build failed"}
& "$PSScriptRoot/QviqPad/build.ps1" -EmbedOnly "$pwd\test.exe"
Set-Location "$PSScriptRoot/tabqa"
foreach($preview in 'yes','glass-save','glass-restore',''){
 $env:QVIQ_PREVIEW=$preview
 if(!$preview){Remove-Item Env:\QVIQ_PREVIEW -ErrorAction SilentlyContinue}
 $p=Start-Process "$pwd\test.exe" -WindowStyle Hidden -PassThru
 if(!$p.WaitForExit(15000)){$p.Kill();throw 'timeout'}
 Write-Host 'preview' $preview 'exit' $p.ExitCode
 if($p.ExitCode){throw 'test failed'}
}
Get-Content ./backdrop-check.txt
Remove-Item -LiteralPath "HKCU:\Software\$key"
Add-Type -AssemblyName System.Drawing
foreach($name in 'light','dark','narrow','overflow','python-dark','python-light','glass-dark','glass-light','glass-compact','prompt-dark','prompt-light','prompt-glass-dark','prompt-glass-light','prompt-tab','prompt-long','menu-file','menu-options','menu-view','menu-lang','menu-edit','menu-search','menu-format','panel-open','panel-save','panel-notice','panel-font','panel-replace','panel-find','panel-print'){
 $img=[Drawing.Bitmap]::FromFile("$pwd\$name.bmp")
 $img.Save("$pwd\$name.png",[Drawing.Imaging.ImageFormat]::Png)
 $img.Dispose()
}
