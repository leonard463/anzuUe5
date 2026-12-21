$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$words=[ordered]@{branch='石 川 町 駅 前 郵 便 局'; post='POST OFFICE';mail='郵 便'; service='ゆうちょ銀行';hours='ATM';hill='山手イタリア山庭園';station='石川町駅';jp='JP';letter='手紙・はがき';other='その他郵便物';brand='日本郵便'}
$answer=[ordered]@{}
foreach($item in $words.GetEnumerator()){
    $font=if($item.Key -in ('post','hours','jp')){'Arial'}else{'Meiryo'}
    $family=[Drawing.FontFamily]::new($font)
    $path=[Drawing.Drawing2D.GraphicsPath]::new()
    try {
        $path.AddString($item.Value,$family,1,288,[Drawing.PointF]::Empty,[Drawing.StringFormat]::GenericTypographic)
        $path.Flatten($null,1.15)
        $pts=$path.PathPoints
        $types=$path.PathTypes
        $loops=[Collections.Generic.List[object]]::new()
        for($i=0;$i -lt $pts.Length;$i++){
            if(($types[$i] -band 7) -eq 0){$line=[Collections.Generic.List[object]]::new(); $loops.Add($line)}
            $line.Add(@([Math]::Round($pts[$i].X,2),[Math]::Round(-$pts[$i].Y,2)))
        }
        $answer[$item.Key]=$loops
    } finally {$path.Dispose();$family.Dispose()}
}
ConvertTo-Json -Depth 6 -Compress -InputObject $answer
