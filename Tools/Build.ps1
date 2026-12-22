param(
    [switch]$RefreshCity,
    [string]$EngineRoot=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\unreal')),
    [ValidateSet('Doctor','Editor','Scenery','Look','Materials','Geometry','House','Street','City','Climate','Mirrors','Media','Steps','Slides','Assets','Facades','Weathering','Review','Controls','Driving','Vending','Play','Package')][string]$Task='Doctor'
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
[pscustomobject]@{Nodes=$scene.nodes.Count;Engine=$engine;MSVC=$compiler;WindowsSDK=$windowsKit;Project=$file}|Format-List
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
function Update-AnzuClimate {
    $mutex=[Threading.Mutex]::new($false,'Local\AnzuUE5YamateClimate')
    try {
        try {$acquired=$mutex.WaitOne(240000)} catch [Threading.AbandonedMutexException] {$acquired=$true}
        if(!$acquired){throw 'Timed out waiting for the weather material writer'}
        Invoke-AnzuEditorJob 'Climate' @('-run=AnzuBake','-AnzuClimate')
        if(!(Select-String -LiteralPath "$log\Climate.log" -SimpleMatch 'Yamate water response ready' -Quiet)){throw 'Wet materials incomplete'}
        if(Select-String -LiteralPath "$log\Climate.log" -Pattern 'Failed to compile Material|invalid parameter None' -Quiet){
            # An older graph can warn on load before the commandlet repairs it.
            Invoke-AnzuEditorJob 'ClimateCheck' @('-run=AnzuBake','-AnzuClimate')
            if(Select-String -LiteralPath "$log\ClimateCheck.log" -Pattern 'Failed to compile Material|invalid parameter None' -Quiet){throw 'Weather shader failure'}
        }
    } finally {
        if($acquired){$mutex.ReleaseMutex()}
        $mutex.Dispose()
    }
}
if($Task -eq 'Climate'){Update-AnzuClimate;return}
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
if($Task -in @('Scenery','Materials','Facades','Assets') -or !(Test-Path "$project\Content\Anzu\Materials\M_AnzuBathWater.uasset") -or !(Test-Path "$project/Content/Anzu/Materials/M_AnzuClothDrop.uasset") -or !(Test-Path "$project/Content/Anzu/Materials/M_AnzuBathMist.uasset")){
    Invoke-AnzuEditorJob 'BathWater' @('-run=pythonscript',('-script="'+$PSScriptRoot+'\BathWater.py"'))
    if(!(Select-String -LiteralPath "$log\BathWater.log" -SimpleMatch 'Anzu bath steam ready' -Quiet) -or (Select-String -LiteralPath "$log\BathWater.log" -SimpleMatch 'Failed to compile Material' -Quiet)){throw 'Bath water material generation failed'}
}
if($Task -eq 'Scenery'){return}
if($applyLook -or $Task -in @('Look','Weathering') -or !(Test-Path "$project\Content\Anzu\Materials\M_IzuJune.uasset") -or !(Test-Path "$project\Content\Anzu\Materials\M_CascadeSheet.uasset")){
    $python=$env:ANZU_NUMPY_PYTHON
    if(!$python){$python=Join-Path ([IO.Path]::GetPathRoot($project)) 'blender-5.2.5-windows-x64\5.2\python\bin\python.exe'}
    & $python -B "$PSScriptRoot\BakeBasin.py"
    if($LASTEXITCODE -ne 0){throw 'Basin or aggregate bake failed'}
    Invoke-AnzuEditorJob 'ImpactSpray' @('-run=pythonscript',('-script="'+$PSScriptRoot+'\ImpactSpray.py"'))
    if(!(Select-String -LiteralPath "$log\ImpactSpray.log" -SimpleMatch 'Anzu impact spray ready' -Quiet)){throw 'Niagara build failed'}
    Invoke-AnzuEditorJob 'Look' @('-run=pythonscript',('-script="'+$PSScriptRoot+'\Look.py"'))
    if(!(Select-String -LiteralPath "$log\Look.log" -SimpleMatch 'Anzu look complete' -Quiet)){throw 'Material refresh failed'}
}
if($Task -in @('Look','Weathering')){Update-AnzuClimate;return}
if($Task -eq 'Media' -or !(Test-Path "$project\Content\Anzu\Materials\M_Petals.uasset") -or (Get-AnzuAssetCount 'Sound' 'S_*.uasset') -lt 28 -or (Get-AnzuAssetCount 'Sound' 'S_anri_*.uasset') -lt 14){
    Invoke-AnzuEditorJob 'WalkMedia' @('-run=pythonscript',('-script="'+$PSScriptRoot+'\WalkMedia.py"'))
}
if($Task -eq 'Steps' -or (Get-AnzuAssetCount 'Sound' 'S_step_*.uasset') -lt 76){
    $clips=@(Get-ChildItem -LiteralPath "$project\Art\Sound" -Filter 'step_*.wav' -File)
    if($clips.Count -ne 76){throw 'Prepare the 76 footstep samples with Tools/Footsteps.py first.'}
    Invoke-AnzuEditorJob 'StepSound' @('-run=pythonscript',('-script="'+$PSScriptRoot+'\WalkMedia.py"'),'-StepsOnly')
    if((Get-AnzuAssetCount 'Sound' 'S_step_*.uasset') -lt 76){throw 'Incomplete footstep import'}
}
if($Task -eq 'Steps' -or (Get-AnzuAssetCount 'Sound' 'S_wade_*.uasset') -lt 8){
    $clips=@(Get-ChildItem -LiteralPath "$project\Art\Sound" -Filter 'wade_*.wav' -File)
    if($clips.Count -ne 8){throw 'Prepare the 8 water contacts with Tools/Wading.py first.'}
    Invoke-AnzuEditorJob 'WadeSound' @('-run=pythonscript',('-script="'+$PSScriptRoot+'\WalkMedia.py"'),'-WadeOnly')
    if((Get-AnzuAssetCount 'Sound' 'S_wade_*.uasset') -lt 8){throw 'Incomplete water contact import'}
}
if($Task -eq 'Slides' -or (Get-AnzuAssetCount 'Sound' 'S_slide_*.uasset') -lt 24){
    $clips=@(Get-ChildItem -LiteralPath "$project\Art\Sound" -Filter 'slide_*.wav' -File)
    if($clips.Count -ne 24){throw 'Prepare the 24 slide samples with Tools/Slides.py first.'}
    Invoke-AnzuEditorJob 'SlideSound' @('-run=pythonscript',('-script="'+$PSScriptRoot+'\WalkMedia.py"'),'-SlidesOnly')
    if((Get-AnzuAssetCount 'Sound' 'S_slide_*.uasset') -lt 24){throw 'Incomplete slide import'}
}
if($Task -in @('Steps','Slides','Media')){return}
if($Task -in @('Materials','Assets') -or (Get-AnzuAssetCount 'Materials' 'M_Anri*.uasset') -ne 3 -or (Get-AnzuAssetCount 'Materials' 'Office*.uasset') -ne 4){
    Invoke-AnzuEditorJob 'AnriMaterials' @('-run=pythonscript',('-script="'+$PSScriptRoot+'\AnriMaterials.py"'))
}
if($Task -in @('Materials','Assets') -or (Get-AnzuAssetCount 'Anime' 'MI_Anime*.uasset') -lt 4 -or (Get-AnzuAssetCount 'Anime' 'MF_*.uasset') -lt 4 -or (Get-AnzuAssetCount 'Anime' 'M_Anime*.uasset') -lt 3 -or !(Test-Path "$project\Content\Anzu\Anime\T_FaceSDF_Neutral.uasset")){
    Invoke-AnzuEditorJob 'Anime' @('-run=pythonscript',('-script="'+$PSScriptRoot+'\Anime.py"'))
    if(!(Select-String -LiteralPath "$log\Anime.log" -SimpleMatch 'Anime ready materials' -Quiet)){throw 'Character material generation failed'}
    if(Select-String -LiteralPath "$log\Anime.log" -SimpleMatch 'Failed to compile Material' -Quiet){throw 'Character shader error'}
}
if($Task -eq 'Materials'){Update-AnzuClimate;return}
if((Get-AnzuAssetCount 'Sound' 'S_vend_*.uasset') -ne 5){
    Invoke-AnzuEditorJob 'DrinkSound' @('-run=pythonscript',('-script="'+$PSScriptRoot+'\WalkMedia.py"'),'-VendingOnly')
    if((Get-AnzuAssetCount 'Sound' 'S_vend_*.uasset') -ne 5){throw 'Drink sound import failed'}
}
$facadesReady=(Test-Path -LiteralPath "$project\Content\Anzu\Architecture\SM_Furniture_0115.uasset") -and (Get-AnzuAssetCount 'Architecture' 'SM_Envelope_*.uasset') -eq 8 -and (Get-AnzuAssetCount 'Architecture' 'SM_Fenestration_*.uasset') -eq 8 -and (Get-AnzuAssetCount 'Architecture' 'SM_Atelier_*.uasset') -eq 52 -and (Get-AnzuAssetCount 'Architecture' 'SM_Horticulture_*.uasset') -eq 1 -and (Get-AnzuAssetCount 'Architecture' 'SM_Facade_*.uasset') -eq 6 -and (Get-AnzuAssetCount 'Architecture' 'SM_Detail_*.uasset') -eq 22
if($Task -in @('Facades','Assets') -or !$facadesReady){
    $blender=$env:BLENDER_EXE
    if(!$blender){$blender=Join-Path ([IO.Path]::GetPathRoot($project)) 'blender-5.2.5-windows-x64\blender.exe'}
    $job=Start-Process -FilePath $blender -WindowStyle Hidden -WorkingDirectory $project -PassThru -Wait -ArgumentList @('--background','--factory-startup','--disable-autoexec','--python-exit-code','1','--python',('"'+$PSScriptRoot+'\StreetFacades.py"')) -RedirectStandardOutput "$log\FacadeModeling.txt" -RedirectStandardError "$log\FacadeModelingError.txt"
    if($job.ExitCode -ne 0){throw 'Blender architectural modeling failed'}
    Invoke-AnzuEditorJob 'DrinkMaterial' @('-run=pythonscript',('-script="'+$PSScriptRoot+'\DrinkMaterial.py"'))
    if(!(Select-String -LiteralPath "$log\DrinkMaterial.log" -SimpleMatch 'Yamate drink artwork ready' -Quiet)){throw 'Drink artwork failed'}
    Invoke-AnzuEditorJob 'Facades' @('-run=AnzuBake','-AnzuFacades')
    if(!(Test-Path "$project\Content\Anzu\Textures\T_YamateRunoff.uasset") -or !(Test-Path "$project\Content\Anzu\Materials\M_YamateLeaf.uasset")){
        Invoke-AnzuEditorJob 'Look' @('-run=pythonscript',('-script="'+$PSScriptRoot+'\Look.py"'))
        if(!(Select-String -LiteralPath "$log\Look.log" -SimpleMatch 'Anzu look complete' -Quiet)){throw 'Runoff material refresh failed'}
    }
    if(!(Test-Path -LiteralPath "$project\Content\Anzu\Architecture\SM_Furniture_0115.uasset") -or (Get-AnzuAssetCount 'Architecture' 'SM_Envelope_*.uasset') -ne 8 -or (Get-AnzuAssetCount 'Architecture' 'SM_Fenestration_*.uasset') -ne 8 -or (Get-AnzuAssetCount 'Architecture' 'SM_Atelier_*.uasset') -ne 52 -or (Get-AnzuAssetCount 'Architecture' 'SM_Horticulture_*.uasset') -ne 1 -or (Get-AnzuAssetCount 'Architecture' 'SM_Facade_*.uasset') -ne 6 -or (Get-AnzuAssetCount 'Architecture' 'SM_Detail_*.uasset') -ne 22){throw 'Incomplete facade library'}
}
if($Task -in @('Facades','Assets','Mirrors') -or !(Test-Path "$project\Content\Anzu\Materials\M_HouseReflection.uasset")){
    Invoke-AnzuEditorJob 'HouseReflection' @('-run=pythonscript',('-script="'+$PSScriptRoot+'\HouseReflection.py"'))
    if(!(Select-String -LiteralPath "$log\HouseReflection.log" -SimpleMatch 'Anzu reflection receiver ready' -Quiet)){throw 'Mirror material failed'}
}
if($Task -in @('Facades','Mirrors')){return}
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
$planIndex=Join-Path $project 'Content\AnzuData\Yamate.json'
$cityReady=Test-Path -LiteralPath $planIndex
if($cityReady) {
    $plan=Get-Content -LiteralPath $planIndex -Raw -Encoding UTF8 | ConvertFrom-Json
    if(!$plan.motors -or !$plan.traffic -or !$plan.lanes){$cityReady=$false}
    foreach($name in @('AnriSchool','AnriOffice','AnzuSchool','AnzuAlice','AnriDisc','AnzuDisc')){
        if(!(Test-Path -LiteralPath "$project\Content\Anzu\Architecture\M_Vinyl_$name.uasset") -or
           !(Test-Path -LiteralPath "$project\Content\Anzu\Textures\T_Vinyl_$name.uasset")){$cityReady=$false}
    }
    foreach($key in $plan.coats.PSObject.Properties.Name) {
        if(!(Test-Path -LiteralPath "$project\Content\Anzu\Architecture\MI_Bluff_$key.uasset")){$cityReady=$false;break}
    }
    foreach($asset in $plan.library) {
        if(!(Test-Path -LiteralPath "$project\Content\Anzu\Architecture\$asset.uasset")){$cityReady=$false;break}
    }
}
if($RefreshCity -or $Task -in @('City','Assets') -or !$cityReady){
    $cityPython=Join-Path ([IO.Path]::GetPathRoot($project)) 'blender-5.2.5-windows-x64\5.2\python\bin\python.exe'
    $previousPath=$env:PYTHONPATH
    try {
        $env:PYTHONPATH="$project\Intermediate\YamatePython"
        & $cityPython -B "$PSScriptRoot\Yamate\Plan.py" --root "$project"
        if($LASTEXITCODE -ne 0){throw 'Yamate plan generation failed. See Tools/Yamate/README.md'}
    } finally { $env:PYTHONPATH=$previousPath }
    Invoke-AnzuEditorJob 'YamateSurfaces' @('-run=pythonscript',('-script="'+$PSScriptRoot+'\Yamate\Glazes.py"'))
    if(!(Select-String -LiteralPath "$log\YamateSurfaces.log" -SimpleMatch 'Yamate surfaces ready:' -Quiet)){throw 'Yamate finishes incomplete'}
    if(!(Select-String -LiteralPath "$log\YamateSurfaces.log" -SimpleMatch 'Yamate vinyl ready:' -Quiet)){throw 'Vehicle prints incomplete'}
    Invoke-AnzuEditorJob 'YamatePlan' @('-run=AnzuBake','-AnzuPlan')
    if(!(Select-String -LiteralPath "$log\YamatePlan.log" -SimpleMatch 'Anzu geometry saved:' -Quiet)){throw 'Yamate bake incomplete'}
    Copy-Item -LiteralPath "$project\Intermediate\YamatePlan\Yamate.json" -Destination $planIndex -Force
    Update-AnzuClimate
    if($Task -eq 'City'){return}
}
else { Update-AnzuClimate }
if($Task -eq 'Driving'){
    New-Item -ItemType Directory -Path "$project\Saved\Review\Drive" -Force | Out-Null
    $driveArgs=@('-game','-windowed','-AnzuReview','-AnzuDriveReview','-NoLoadingScreen')
    $checkArgs=$driveArgs+@('-AnzuDetail=0','-ResX=800','-ResY=450')
    $vehicleErrors='Error: DRIVE|Missing vehicle mesh|Missing vinyl material|Failed to compile Material'
    Invoke-AnzuEditorJob 'DriveDynamics' ($checkArgs+'-DriveDynamics')
    if(!(Select-String -LiteralPath "$log\DriveDynamics.log" -SimpleMatch 'DYNAMICS complete' -Quiet) -or
        @(Select-String -LiteralPath "$log\DriveDynamics.log" -Pattern 'DYNAMICS .+ ok=1 ').Count -ne 10 -or
        (Select-String -LiteralPath "$log\DriveDynamics.log" -Pattern $vehicleErrors -Quiet)){
        throw 'Vehicle handling checks failed'
    }
    Invoke-AnzuEditorJob 'DriveSurvey' ($checkArgs+@('-DriveSurvey','-DriveTicks=10000'))
    $vehicles=(Get-Content -LiteralPath $planIndex -Raw -Encoding UTF8 | ConvertFrom-Json).traffic.Count
    if(!(Select-String -LiteralPath "$log\DriveSurvey.log" -SimpleMatch 'SURVEY complete' -Quiet) -or
        @(Select-String -LiteralPath "$log\DriveSurvey.log" -Pattern 'SURVEY \d+ .+ found=').Count -ne $vehicles -or
        (Select-String -LiteralPath "$log\DriveSurvey.log" -Pattern $vehicleErrors -Quiet)){
        throw 'Parking or route checks failed'
    }
    Invoke-AnzuEditorJob 'DriveReview' ($driveArgs+@('-ResX=1280','-ResY=720','-AnzuDetail=2'))
    if(!(Select-String -LiteralPath "$log\DriveReview.log" -SimpleMatch 'DRIVE review complete' -Quiet) -or
        @(Select-String -LiteralPath "$log\DriveReview.log" -Pattern 'DRIVE .+ exited=1').Count -ne 11 -or
        @(Select-String -LiteralPath "$log\DriveReview.log" -Pattern 'DRIVE .+ knuckle=').Count -ne 44 -or
        @(Select-String -LiteralPath "$log\DriveReview.log" -Pattern 'DRIVE .+ blocked=0 auto=1').Count -ne 8 -or
        !(Select-String -LiteralPath "$log\DriveReview.log" -Pattern 'DRIVE Chair speed=[1-9].+ blocked=0 auto=0 nitro=1\.00' -Quiet) -or
        (Select-String -LiteralPath "$log\DriveReview.log" -Pattern $vehicleErrors -Quiet)){
        throw 'Vehicle checks failed'
    }
    return
}
if($Task -eq 'Vending'){
    New-Item -ItemType Directory -Path "$project\Saved\Review" -Force | Out-Null
    Invoke-AnzuEditorJob 'VendChecks' @('-game','-ResX=1600','-ResY=900','-windowed','-AnzuReview','-AnzuVendingReview','-AnzuDetail=2','-NoLoadingScreen')
    if(!(Select-String -LiteralPath "$log\VendChecks.log" -Pattern 'Vend review checks [1-9][0-9]* failed 0' -Quiet)){throw 'Vending review failed'}
    if(Select-String -LiteralPath "$log\VendChecks.log" -Pattern 'Anzu missing audio|Failed to compile Material|M_YamateDrinks.*missing usage' -Quiet){throw 'Vending asset failure'}
    return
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
    Copy-Item -LiteralPath "$project\Build\VehicleAudio.txt" -Destination "$project\Playable\Windows\VehicleAudio.txt" -Force
    Copy-Item -LiteralPath "$project\Build\GSI.txt" -Destination "$project\Playable\Windows\GSI.txt" -Force
    & "$PSScriptRoot\BuildUpdater.ps1" -Windows "$project\Playable\Windows"
    Get-ChildItem -LiteralPath "$project\Playable" -Recurse -Filter 'AnzuUE5.exe'|ForEach-Object FullName
}
