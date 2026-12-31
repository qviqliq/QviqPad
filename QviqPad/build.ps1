param([string]$EmbedOnly)
$ErrorActionPreference="Stop"
Set-Location $PSScriptRoot
$env:BLOOD_CPU='generic'
if(!$EmbedOnly){
blood check
if($LASTEXITCODE){throw 'check'}
blood test
if($LASTEXITCODE){throw 'tests'}
blood build --release -o QviqPad.exe
if($LASTEXITCODE){throw 'build'}
$EmbedOnly="$pwd\QviqPad.exe"
}
$rc=(Get-ChildItem 'C:\Program Files (x86)\Windows Kits\10\bin\*\x64\rc.exe'|Sort-Object FullName -Descending|Select-Object -First 1).FullName
& $rc /nologo /fo app.res app.rc
if($LASTEXITCODE){throw 'resources'}
if(!('QPadResources' -as [type])){
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.IO;
public class QPadResources {
 [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)] static extern IntPtr BeginUpdateResource(string exe,bool clean);
 [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)] static extern bool UpdateResource(IntPtr h,IntPtr type,IntPtr id,ushort lang,byte[] bytes,uint size);
 [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)] static extern bool EndUpdateResource(IntPtr h,bool discard);
 public static void Embed(string exe,string file){
  var h=BeginUpdateResource(exe,false);
  if(h==IntPtr.Zero)throw new Exception("Cannot open executable");
  try{
   using(var r=new BinaryReader(File.OpenRead(file))){
    while(r.BaseStream.Position<r.BaseStream.Length){
     var start=r.BaseStream.Position;int n=r.ReadInt32(),hdr=r.ReadInt32();
     if(r.ReadUInt16()!=65535)throw new Exception("resource type");
     var type=r.ReadUInt16();
     if(r.ReadUInt16()!=65535)throw new Exception("resource name");
     var id=r.ReadUInt16();
     r.BaseStream.Position=start+hdr;
     if(n>0&&!UpdateResource(h,(IntPtr)type,(IntPtr)id,0x409,r.ReadBytes(n),(uint)n))throw new Exception("UpdateResource");
     r.BaseStream.Position=start+hdr+((n+3)&~3);
    }
   }
  }catch{EndUpdateResource(h,true);throw;}
  if(!EndUpdateResource(h,false))throw new Exception("EndUpdateResource");
 }
}
'@
}
[QPadResources]::Embed($EmbedOnly,"$pwd\app.res")
