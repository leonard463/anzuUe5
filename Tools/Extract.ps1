param([Parameter(Mandatory)][string]$UnityProject,[string]$UnityExe,[string]$AnzArchive=$env:ANZU_BODY_ARCHIVE,[string]$AnzReference=$env:ANZU_REFERENCE)
$ErrorActionPreference="Stop"
$root=(Resolve-Path -LiteralPath "$PSScriptRoot\..").Path
$source=(Resolve-Path -LiteralPath $UnityProject).Path
if(!$UnityExe){$UnityExe=(Get-Content -LiteralPath "$source\Local\paths.json" -Raw -Encoding UTF8|ConvertFrom-Json).unity}
$work=Join-Path $root "Saved\UnityRead"
$data=Join-Path $root "Content\AnzuData"
foreach($item in @($work,$data,"$data\Meshes","$data\Textures","$data\Motion")){
    New-Item -ItemType Directory -Force -Path $item |Out-Null
}
foreach($item in 'Assets','ProjectSettings','Packages'){
    & robocopy "$source\$item" "$work\$item" /E /XJ /R:1 /W:1 /NFL /NDL /NJH /NJS /NP
    if($LASTEXITCODE -ge 8){throw "Copy failed for $item"}
}
foreach($name in 'Limewash','LinenWeave','LimewashDetail','LinenWeaveDetail'){
    $path=Join-Path $work "Assets\Generated\$name.asset"
    [IO.File]::WriteAllText($path, [IO.File]::ReadAllText($path).Replace("m_IsReadable: 0","m_IsReadable: 1"))
}
Copy-Item -LiteralPath "$PSScriptRoot\ExportAnzu.cs" -Destination "$work\Assets\Editor\ExportAnzu.cs" -Force
Copy-Item -Path "$source\Assets\StreamingAssets\Motion\*" -Exclude *.meta -Destination "$data\Motion" -Force
$log=Join-Path $root "Saved\Extract.log"
$argsList=@('-batchmode','-nographics','-noaudio','-quit','-projectPath',('"{0}"' -f $work),'-logFile',('"{0}"' -f $log),'-executeMethod','ExportAnzu.Run','-anzuDest',('"{0}"' -f $data),'-job-worker-count','4')
$job=Start-Process -FilePath $UnityExe -WindowStyle Hidden -WorkingDirectory $work -PassThru -ArgumentList $argsList -Wait
Select-String -LiteralPath $log -Pattern 'error CS|Exception:|Anzu export'|ForEach-Object Line
if($job.ExitCode -or !(Select-String -LiteralPath $log -SimpleMatch 'Anzu export complete')){throw "See Saved\Extract.log"}
if($AnzArchive){
    $blender=if($env:BLENDER_EXE){$env:BLENDER_EXE}else{'blender.exe'}
    & $blender --background --factory-startup --disable-autoexec --python-exit-code 1 -P "$PSScriptRoot\ImportAnzBody.py" -- $AnzArchive $AnzReference
    if($LASTEXITCODE -ne 0){throw "AnzBody import failed"}
}
