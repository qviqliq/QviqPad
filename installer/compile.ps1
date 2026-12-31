param([string]$Compiler="makensis.exe", [switch]$TestBuild)
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$source=[IO.File]::ReadAllText("$pwd\..\QviqPad\formats.blood")
$types=@([regex]::Matches($source,'\*(\.[a-z0-9]+)(?=;|")') | ForEach-Object {$_.Groups[1].Value})+'.inf' | Sort-Object -Unique
if('.py' -notin $types -or '.txt' -notin $types){throw 'Missing format list'}
$lines=@('!macro Formats MODE')
foreach($ext in $types){
 $context=[int]($ext -notin '.txt','.log','.scp','.wtx','.inf')
 $lines+=(' !insertmacro ${MODE} "'+$ext+'" '+$context)
}
$lines+='!macroend'
[IO.File]::WriteAllLines("$pwd\types.nsh",$lines,[Text.UTF8Encoding]::new($true))
$flags=@('/V2','/INPUTCHARSET','UTF8')
if($TestBuild){$flags+='/DQA'}
& $Compiler @flags QviqPad.nsi
if($LASTEXITCODE){throw "makensis exit $LASTEXITCODE"}
