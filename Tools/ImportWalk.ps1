param([Parameter(Mandatory)][string]$UnityProject,[string]$FFmpeg='ffmpeg')
$ErrorActionPreference='Stop'
$src=(Resolve-Path -LiteralPath "$UnityProject\Assets\Resources\Local").Path
$target=Join-Path $PSScriptRoot '..\Content\AnzuData\Media'
$audio=Join-Path $PSScriptRoot '..\Art\Sound'
New-Item -ItemType Directory -Force -Path "$target\Clover",$audio | Out-Null
foreach($file in Get-ChildItem -LiteralPath "$src\Clover" -File){
    if($file.Extension -in '.png','.json'){Copy-Item -LiteralPath $file.FullName -Destination "$target\Clover"}
}
foreach($file in Get-ChildItem -LiteralPath $src -File){
    if($file.Name -match '^(cg\d+|wish\d+|poster)\.png$'){Copy-Item -LiteralPath $file.FullName -Destination $target}
}
foreach($file in Get-ChildItem -LiteralPath $src -File -Recurse){
    if($file.Extension -in '.ogg','.wav','.mp3'){
        $channels=if($file.BaseName -in 'park','cape'){2}else{1}
        & $FFmpeg -nostdin -loglevel error -y -i $file.FullName -vn -ar 44100 -ac $channels -c:a pcm_s16le (Join-Path $audio ($file.BaseName+'.wav'))
        if($LASTEXITCODE){throw $file.Name}
    }
}
"$((Get-ChildItem -LiteralPath $target -File -Recurse).Count) walk assets, $((Get-ChildItem -LiteralPath $audio -Filter '*.wav').Count) sounds"
