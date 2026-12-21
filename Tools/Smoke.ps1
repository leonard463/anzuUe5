param([ValidateRange(0,5)][int]$Detail=0,[switch]$Bootstrap,[ValidateRange(0,6)][int]$Upscale=1)
$ErrorActionPreference='Stop'
if(!$PSBoundParameters.ContainsKey('Upscale') -and $Detail -ge 3){ $Upscale=if($Detail -eq 5){6}else{5} }
$project=(Resolve-Path -LiteralPath "$PSScriptRoot\..").Path
$game=Join-Path $project 'Playable\Windows'
$exe=Join-Path $game 'AnzuUE5\Binaries\Win64\AnzuUE5-Win64-Shipping.exe'
if($Bootstrap){$exe=Join-Path $game 'AnzuUE5.exe'}
if(!(Test-Path -LiteralPath $exe)){throw "Missing $exe"}
$when=Get-Date
$watch=[Diagnostics.Stopwatch]::StartNew()
$proc=Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe) -WindowStyle Hidden -PassThru -ArgumentList @('-nosound','-NoSplash','-Unattended','-RenderOffscreen','-windowed','-ResX=2560','-ResY=1440','-ForceRes','-NoVSync','-AnzuCheckBoot',"-AnzuDetail=$Detail","-AnzuUpscale=$Upscale")
if(!$proc.WaitForExit(150000)){
  if(!$proc.HasExited){$proc.Kill();$proc.WaitForExit()}
  throw 'Boot test timed out'
}
"Shipping ExitCode=$($proc.ExitCode) wall time=$([int]$watch.Elapsed.TotalSeconds)s"
$roots=@("$env:LOCALAPPDATA\AnzuUE5\Saved","$game\AnzuUE5\Saved","$project\Saved")
foreach($folder in $roots){
  $file=Join-Path $folder 'AnzuBoot.txt'
  if((Test-Path -LiteralPath $file) -and (Get-Item -LiteralPath $file).LastWriteTime -ge $when){
    $result=Get-Content -LiteralPath $file -Raw
    if($result -match '^Ground=[01] Input=[01] Sections='){
      Remove-Item -LiteralPath $file -Force
      "Detail=$Detail $result Saved=$folder"
      if($proc.ExitCode -ne 0 -or $result -notmatch '^Ground=1 Input=1 Sections=25 Cabinet=1 Fountain=1 Garden=1' -or $result -notmatch 'View=2560x1440 UI=1 Sounds=28'){throw 'Unexpected boot result'}
      if($Upscale -eq 0 -and $result -notmatch 'DLSSMode=0 DLSSActive=0'){throw 'TSR test failed'}
      return
    }
  }
}
throw 'Boot file not produced'
