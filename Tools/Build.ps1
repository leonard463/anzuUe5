param(
    [string]$EngineRoot=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\unreal')),
    [ValidateSet('Doctor','Editor','Scenery','Look','Materials','Geometry','House','Street','Media','Assets','Facades','Weathering','Review','Controls','Play','Package')][string]$Task='Doctor'
)
$ErrorActionPreference='Stop'
$project=(Resolve-Path -LiteralPath "$PSScriptRoot\..").Path
$file=Join-Path $project 'AnzuUE5.uproject'
$log=Join-Path $project 'Saved\Build'
New-Item -ItemType Directory -Force -Path $log|Out-Null
$engines=@($EngineRoot)+@(Get-ChildItem -LiteralPath $EngineRoot -Directory|Where-Object {$_.Name -like 'UE_5.*'}|Sort-Object Name -Descending|ForEach-Object FullName)
$engine=$engines |Where-Object {Test-Path -LiteralPath "$_\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"}|Select-Object -First 1
$vswhere=Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
$compiler=if(Test-Path -LiteralPath $vswhere){& $vswhere -products '*' -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath}
$kits=(Get-ItemProperty -Path 'HKLM:\SOFTWARE\Microsoft\Windows Kits\Installed Roots' -ErrorAction SilentlyContinue).KitsRoot10
$windowsKit=if($kits){Get-ChildItem -Path "$kits\Include\10.*\um\Windows.h" -ErrorAction SilentlyContinue|Sort-Object FullName -Descending|Select-Object -First 1 -ExpandProperty FullName}
$scene=Get-Content -LiteralPath "$project\Content\AnzuData\scene.json" -Raw -Encoding UTF8 | ConvertFrom-Json
[pscustomobject]@{Version=$scene.version;Nodes=$scene.nodes.Count;Engine=$engine;MSVC=$compiler;WindowsSDK=$windowsKit;Project=$file}|Format-List
if($Task -eq 'Doctor'){return}
if(!$engine){throw "Install Unreal Engine 5 in $EngineRoot first."}
if(!$compiler -or !$windowsKit){throw 'MSVC x64 and the Windows SDK are needed. See Tools\SetupBuildTools.ps1.'}
$ver=Get-Content -LiteralPath "$engine\Engine\Build\Build.version" -Raw|ConvertFrom-Json
if($ver.MajorVersion -ne 5){throw 'UE 5 is required'}
$association="$($ver.MajorVersion).$($ver.MinorVersion)"
$original=[IO.File]::ReadAllText($file)
$updated=$original -replace '"EngineAssociation": "[0-9.]+"',('"EngineAssociation": "'+$association+'"')
if($updated -ne $original){[IO.File]::WriteAllText($file,$updated)}
$batch="$engine\Engine\Build\BatchFiles"
$editor="$engine\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
${env:UE-ZenDataPath}=Join-Path (Split-Path $engine) 'DerivedData\Zen'
${env:UE-LocalDataCachePath}=Join-Path (Split-Path $engine) 'DerivedData\Local'
function Invoke-AnzuEditorJob([string]$Step,[string[]]$Options){
    $argsList=@(('"'+$file+'"'),'-unattended','-nosound','-nop4','-nosplash','-RenderOffscreen','-AllowCommandletRendering',('-abslog="'+$log+'\'+$Step+'.log"'))+$Options
    $job=Start-Process -FilePath $editor -WindowStyle Hidden -ArgumentList $argsList -Wait -PassThru -WorkingDirectory $project
    if($job.ExitCode -ne 0){throw "Unreal job failed. See $log\$Step.log"}
}
& "$batch\Build.bat" AnzuUE5Editor Win64 Development "-Project=$file" -WaitMutex -NoUBTMakefiles -ForceHeaderGeneration -NoHotReloadFromIDE -MaxParallelActions=3
if($LASTEXITCODE -ne 0){throw 'AnzuUE5Editor compilation failed'}
if($Task -eq 'Editor'){return}
function Get-AnzuAssetCount([string]$Folder,[string]$Pattern){
    return (Get-ChildItem -LiteralPath "$project\Content\Anzu\$Folder" -Filter $Pattern -ErrorAction SilentlyContinue|Measure-Object).Count
}
$garments=Join-Path $project 'Content\AnzuData\GarmentLODs.bin'
if($Task -eq 'Assets' -or !(Test-Path -LiteralPath $garments)){
    $blenderPython=Join-Path ([IO.Path]::GetPathRoot($project)) 'blender-5.2.5-windows-x64\5.2\python\bin\python.exe'
    & $blenderPython -B "$PSScriptRoot\GarmentLOD.py"
    if($LASTEXITCODE -ne 0){throw 'Garment LOD bake failed'}
}
$weatherFile=Join-Path $project 'Art\Surfaces\YamateWear.png'
if ($Task -in @('Weathering','Assets') -or !(Test-Path -LiteralPath $weatherFile)){
    $python=$env:ANZU_NUMPY_PYTHON
    if(!$python){$python=Join-Path ([IO.Path]::GetPathRoot($project)) 'blender-5.2.5-windows-x64\5.2\python\bin\python.exe'}
    & $python -B "$PSScriptRoot\StreetWear.py"
    if($LASTEXITCODE -ne 0){throw 'Street weathering generation failed'}
}
$static=($scene.meshes|Where-Object {!$_.skin}|Measure-Object).Count
if($Task -in @('Materials','Assets') -or (Get-AnzuAssetCount 'Materials' 'MI_*.uasset') -ne $scene.materials.Count){
    Invoke-AnzuEditorJob 'Materials' @('-run=pythonscript',('-script="'+$PSScriptRoot+'\Materials.py"'))
    if((Get-AnzuAssetCount 'Materials' 'MI_*.uasset') -ne $scene.materials.Count){throw 'Incomplete materials'}
    $applyLook=$true
}
if (!$applyLook -and ($Task -eq 'Weathering' -or !(Test-Path "$project\Content\Anzu\Textures\T_YamateWear.uasset"))){
    Invoke-AnzuEditorJob 'Weathering' @('-run=pythonscript','-AnzuWeathering',('-script="'+$PSScriptRoot+'\Materials.py"'))
    if(!(Select-String -LiteralPath "$log\Weathering.log" -SimpleMatch 'Anzu materials complete' -Quiet)){throw 'Street material build failed'}
}
if($Task -in @('Scenery','Materials','Assets') -or !(Test-Path "$project\Content\Anzu\Materials\M_CloverVortex.uasset") -or !(Test-Path "$project\Content\Anzu\Materials\M_CloverArrival.uasset")){
    Invoke-AnzuEditorJob 'Portal' @('-run=pythonscript',('-script="'+$PSScriptRoot+'\Portal.py"'))
    if(!(Select-String -LiteralPath "$log\Portal.log" -SimpleMatch 'Anzu clover passage ready' -Quiet)){throw 'Portal material generation failed'}
}
if($Task -in @('Scenery','Materials','Assets') -or !(Test-Path "$project\Content\Anzu\Materials\M_MeadowTrail.uasset")){
    Invoke-AnzuEditorJob 'Meadow' @('-run=pythonscript',('-script="'+$PSScriptRoot+'\Meadow.py"'))
    if(!(Select-String -LiteralPath "$log\Meadow.log" -SimpleMatch 'Anzu meadow trail ready' -Quiet)){throw 'Meadow material generation failed'}
}
if($Task -eq 'Scenery'){return}
if ($Task -eq 'Weathering' -and !$applyLook){return}
if($applyLook -or $Task -eq 'Look' -or !(Test-Path "$project\Content\Anzu\Materials\M_IzuJune.uasset") -or !(Test-Path "$project\Content\Anzu\Materials\M_CascadeSheet.uasset")){
    $python=$env:ANZU_NUMPY_PYTHON
    if(!$python){$python=Join-Path ([IO.Path]::GetPathRoot($project)) 'blender-5.2.5-windows-x64\5.2\python\bin\python.exe'}
    & $python -B "$PSScriptRoot\BakeBasin.py"
    if($LASTEXITCODE -ne 0){throw 'Basin or aggregate bake failed'}
    Invoke-AnzuEditorJob 'ImpactSpray' @('-run=pythonscript',('-script="'+$PSScriptRoot+'\ImpactSpray.py"'))
    if(!(Select-String -LiteralPath "$log\ImpactSpray.log" -SimpleMatch 'Anzu impact spray ready' -Quiet)){throw 'Niagara build failed'}
    Invoke-AnzuEditorJob 'Look' @('-run=pythonscript',('-script="'+$PSScriptRoot+'\Look.py"'))
    if(!(Select-String -LiteralPath "$log\Look.log" -SimpleMatch 'Anzu look complete' -Quiet)){throw 'Material refresh failed'}
}
if($Task -in @('Look','Weathering')){return}
if($Task -eq 'Media' -or !(Test-Path "$project\Content\Anzu\Materials\M_Petals.uasset") -or (Get-AnzuAssetCount 'Sound' 'S_*.uasset') -lt 28 -or (Get-AnzuAssetCount 'Sound' 'S_anri_*.uasset') -lt 14){
    Invoke-AnzuEditorJob 'WalkMedia' @('-run=pythonscript',('-script="'+$PSScriptRoot+'\WalkMedia.py"'))
}
if($Task -eq 'Media'){return}
if($Task -in @('Materials','Assets') -or (Get-AnzuAssetCount 'Materials' 'M_Anri*.uasset') -ne 3 -or (Get-AnzuAssetCount 'Materials' 'Office*.uasset') -ne 4){
    Invoke-AnzuEditorJob 'AnriMaterials' @('-run=pythonscript',('-script="'+$PSScriptRoot+'\AnriMaterials.py"'))
}
if($Task -eq 'Materials'){return}
$facadesReady=(Get-AnzuAssetCount 'Architecture' 'SM_Facade_*.uasset') -eq 6 -and (Get-AnzuAssetCount 'Architecture' 'SM_Detail_*.uasset') -eq 22
if($Task -in @('Facades','Assets') -or !$facadesReady){
    $blender=$env:BLENDER_EXE
    if(!$blender){$blender=Join-Path ([IO.Path]::GetPathRoot($project)) 'blender-5.2.5-windows-x64\blender.exe'}
    $job=Start-Process -FilePath $blender -WindowStyle Hidden -WorkingDirectory $project -PassThru -Wait -ArgumentList @('--background','--factory-startup','--disable-autoexec','--python-exit-code','1','--python',('"'+$PSScriptRoot+'\StreetFacades.py"')) -RedirectStandardOutput "$log\FacadeModeling.txt" -RedirectStandardError "$log\FacadeModelingError.txt"
    if($job.ExitCode -ne 0){throw 'Blender architectural modeling failed'}
    Invoke-AnzuEditorJob 'Facades' @('-run=AnzuBake','-AnzuFacades')
    if((Get-AnzuAssetCount 'Architecture' 'SM_Facade_*.uasset') -ne 6 -or (Get-AnzuAssetCount 'Architecture' 'SM_Detail_*.uasset') -ne 22){throw 'Incomplete facade library'}
}
if($Task -in @('Facades','Assets') -or !(Test-Path "$project\Content\Anzu\Materials\M_HouseReflection.uasset")){
    Invoke-AnzuEditorJob 'HouseReflection' @('-run=pythonscript',('-script="'+$PSScriptRoot+'\HouseReflection.py"'))
    if(!(Select-String -LiteralPath "$log\HouseReflection.log" -SimpleMatch 'Anzu reflection receiver ready' -Quiet)){throw 'Mirror material failed'}
}
if($Task -eq 'Facades'){return}
if($Task -eq 'Street'){
    Invoke-AnzuEditorJob 'Street' @('-run=AnzuBake','-AnzuStreetOnly')
    return
}
if($Task -eq 'House'){
    Invoke-AnzuEditorJob 'House' @('-run=AnzuBake','-AnzuHouseOnly')
    return
}
if($Task -in @('Geometry','Assets') -or (Get-AnzuAssetCount 'Geometry' 'SM_*.uasset') -ne $static){
    Invoke-AnzuEditorJob 'Geometry' @('-run=AnzuBake')
    if((Get-AnzuAssetCount 'Geometry' 'SM_*.uasset') -ne $static){throw 'Incomplete meshes'}
}
if($Task -in @('Review','Controls')){
    New-Item -ItemType Directory -Path "$project\Saved\Review" -Force|Out-Null
    $tests=@('-game','-ResX=1600','-ResY=900','-windowed','-AnzuReview','-AnzuDetail=1','-NoSplash','-NoLoadingScreen')
    if($Task -eq 'Controls'){$tests+='-AnzuControls'}
    Invoke-AnzuEditorJob $Task $tests
    if(!(Select-String -LiteralPath "$log\$Task.log" -SimpleMatch 'Anzu review completed' -Quiet)){throw 'Gameplay review incomplete'}
    if(!(Select-String -LiteralPath "$log\$Task.log" -Pattern 'Anzu story checks passed=[1-9][0-9]* failed=0' -Quiet)){throw 'Gameplay checks failed'}
    if(Select-String -LiteralPath "$log\$Task.log" -Pattern 'Anzu image missing|Anzu missing audio|Failed to compile Material' -Quiet){throw 'Review asset error'}
}
if($Task -eq 'Play'){
    Start-Process -FilePath "$engine\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList @(('"'+$file+'"'),'-game','-nosound','-windowed','-ResX=1600','-ResY=900')
}
if($Task -eq 'Package'){
    & "$batch\RunUAT.bat" BuildCookRun "-project=$file" -noP4 -utf8output -unattended -platform=Win64 -clientconfig=Shipping -map=/Engine/Maps/Entry -build -cook -stage -pak -iostore -nodebuginfo -archive "-archivedirectory=$project\Playable"
    if($LASTEXITCODE -ne 0){throw 'Windows packaging failed'}
    Copy-Item -LiteralPath "$project\Build\GSI.txt" -Destination "$project\Playable\Windows\GSI.txt" -Force
    Get-ChildItem -LiteralPath "$project\Playable" -Recurse -Filter 'AnzuUE5.exe'|ForEach-Object FullName
}
