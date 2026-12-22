param([Parameter(Mandatory)][string]$Windows)
$ErrorActionPreference='Stop'
$compiler=Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
$key=Join-Path $PSScriptRoot 'AnzuPublic.txt'
$source=Join-Path $PSScriptRoot 'AnzuUpdate.cs'
$config=Get-Content -LiteralPath "$PSScriptRoot\..\Config\DefaultGame.ini" -Raw
if($config -notmatch '(?m)^ProjectVersion=(\d+\.\d+\.\d+)\s*$'){throw 'Invalid ProjectVersion'}
$version=$Matches[1]
& $compiler /nologo /optimize+ /platform:x64 /codepage:65001 /nowarn:0649 /r:System.Web.Extensions.dll /r:System.Windows.Forms.dll "/resource:$key,AnzuPublic" "/out:$Windows\AnzuUpdate.exe" $source
if($LASTEXITCODE -ne 0){throw 'AnzuUpdate compilation failed'}
[IO.File]::WriteAllText((Join-Path $Windows 'AnzuVersion.txt'),$version)
