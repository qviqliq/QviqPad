$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
New-Item -ItemType Directory -Path qa -Force | Out-Null
Copy-Item QviqPad/*.blood,QviqPad/*.h qa -Force
$c="#define QPAD_NO_SESSION 1`n"+[IO.File]::ReadAllText("$pwd\QviqPad\win32.c")
$c=$c.Replace('WCHAR msg[2048];','ExitProcess(60+flags);WCHAR msg[2048];').Replace('ShowWindow(win,SW_SHOWNORMAL)','ShowWindow(win,SW_HIDE)')
$c=$c.Replace('int bp_next(void){',@'
int bp_next(void){
 static int step=0;
 if(filterIndex(L"")!=2||filterIndex(L"main.PY")!=3||filterIndex(L"data.pyi")!=3||
    filterIndex(L"lib.pyw")!=3||filterIndex(L"test.blood")!=4||filterIndex(L"file.xyz")!=1)ExitProcess(55);
 if(!*path)ExitProcess(50);
 if(step++==0){
  if(send(EM_GETMODIFY,0,0))ExitProcess(51);
  if(wcsstr(path,L"edit.")){
   send(EM_SETSEL,-1,-1);send(EM_REPLACESEL,TRUE,L"Я");
   if(!send(EM_GETMODIFY,0,0))ExitProcess(52);
  }
  if(wcsstr(path,L"replace.")){
    wcscpy_s(findbuf,1024,L"кот");wcscpy_s(repl,1024,L"пёс");fr.Flags=FR_DOWN;
    bp_action(86);int count=0;while(bp_search(26)==1&&count<10)count++;bp_action(87);
    if(count!=2)ExitProcess(53);
  }
  return 4;
 }
 if(send(EM_GETMODIFY,0,0))ExitProcess(54);
 return -1;
'@)
Set-Location qa
[IO.File]::WriteAllText("$pwd\win32.c",$c)
blood build --release -o verify.exe
if($LASTEXITCODE){throw 'compile'}
$plain=[Text.UTF8Encoding]::new($false)
$cases=@(
  @('пусто','',$plain),@('путь с пробелами',"Привет 🌍! раз два''3`r`nвторая строка`r`n",$plain),
  @('bom',"Уже`nготово",[Text.UTF8Encoding]::new($true)),@('le',"Строка`rДругая`r",[Text.Encoding]::Unicode),
  @('be',"Hello`r`nТест 😸",[Text.Encoding]::BigEndianUnicode),@('ansi',"Мороз — хорошо!",[Text.Encoding]::GetEncoding(1251)),
  @('mix',"abc`nabc`r`nabc`rabc`n",$plain),@('edit',"Новое`n",$plain),@('replace',"кот — кот",$plain),
  @('many',("абвгд`n"*50000),$plain),@('rtf','{\rtf1\ansi This is plain text}',$plain)
)
foreach($x in $cases){
 $file=Join-Path $pwd ($x[0]+'.txt')
 if($x[0] -eq 'many'){
  $file=Join-Path $pwd 'много строк.txt'
 }
 [IO.File]::WriteAllText($file,$x[1],$x[2])
 $expected=$x[1]
 if($x[0] -eq 'edit'){$expected+='Я'}
 if($x[0] -eq 'replace'){$expected='пёс — пёс'}
 [IO.File]::WriteAllText("$pwd\expect",$expected,$x[2])
 $p=Start-Process "$pwd\verify.exe" -WindowStyle Hidden -ArgumentList ('"'+$file+'"') -PassThru
 if(!$p.WaitForExit(10000)){$p.Kill();throw "hang $file"}
 $result=(Get-FileHash $file).Hash -eq (Get-FileHash ./expect).Hash
 Write-Host $x[0] $p.ExitCode $result
 if(!$result -or $p.ExitCode){$fail=$true}
}
foreach($ext in 'py','pyw','pyi','js','ts','json','ps1','sh','bat','cpp','html','css','md','blood','yaml','sql'){
 $file=Join-Path $pwd ("проверка с пробелом."+$ext)
 $sample="# Тест 🐍"+[Environment]::NewLine+"def hello():"+[char]10+[char]9+"print('Привет')  "+[char]10
 [IO.File]::WriteAllText($file,$sample,$plain)
 $before=(Get-FileHash $file).Hash
 $p=Start-Process "$pwd\verify.exe" -WindowStyle Hidden -ArgumentList ('"'+$file+'"') -PassThru
 if(!$p.WaitForExit(10000)){$p.Kill();throw "hang $file"}
 if($before -ne (Get-FileHash $file).Hash -or $p.ExitCode -or (Test-Path "$file.txt")){throw "round trip failed $ext $($p.ExitCode)"}
 Write-Host $ext 'OK'
 if($ext -eq 'blood'){Remove-Item -LiteralPath $file}
}
if($fail){throw "failed tests"}



