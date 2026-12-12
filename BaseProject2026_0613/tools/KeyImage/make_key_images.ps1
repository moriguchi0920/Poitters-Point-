# キーボードのキーの画像(通常 / 押した形)を作る
#  HUD の操作案内(src/Game/System/PoittersPoint_HUD.cpp)で使う
#  data/Game/Image/Key/Key_<名前>.png と Key_<名前>_Down.png を出力する
#
#  使い方: PowerShell で  .\make_key_images.ps1
#  キーを増やす時は、下の「作るキー」に追加して実行し、HUD の KEY_NAMES にも名前を追加する
#  一部のキーだけ作り直す時は  .\make_key_images.ps1 -Only Up,Down,Left,Right  のように名前を指定する
#  矢印キー(Key_Up / Key_Down / Key_Left / Key_Right)はキャラクターセレクトと確認ポップアップの操作案内で使う
param(
    [string]$OutDir = (Join-Path $PSScriptRoot "..\..\data\Game\Image\Key"),
    [string[]]$Only = @()
)

# そのキーを作るか(-Only の指定が無ければ全部作る)
function Test-Make([string]$name) { return ($Only.Count -eq 0) -or ($Only -contains $name) }

Add-Type -AssemblyName System.Drawing
New-Item -ItemType Directory -Force $OutDir | Out-Null

# 角の丸い四角形
function New-RoundPath([float]$x, [float]$y, [float]$w, [float]$h, [float]$r) {
    $p = New-Object Drawing.Drawing2D.GraphicsPath
    $d = $r * 2
    $p.AddArc($x, $y, $d, $d, 180, 90)
    $p.AddArc($x + $w - $d, $y, $d, $d, 270, 90)
    $p.AddArc($x + $w - $d, $y + $h - $d, $d, $d, 0, 90)
    $p.AddArc($x, $y + $h - $d, $d, $d, 90, 90)
    $p.CloseFigure()
    return $p
}

# キーを1つ作る
#  $pressed: 押した形(上面が下がり、側面が薄くなる)
#  $arrow:   空でなければ文字の代わりに矢印の三角を描く(Up / Down / Left / Right)
function New-Key([string]$label, [string]$file, [int]$width, [bool]$pressed, [float]$fontSize, [string]$arrow = "") {
    $height = 112
    $bmp = New-Object Drawing.Bitmap $width, $height, ([Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = 'AntiAlias'
    $g.TextRenderingHint = 'AntiAliasGridFit'
    $g.Clear([Drawing.Color]::Transparent)

    $m      = 6.0                                    # 外側の余白(縁取り分)
    $depth  = if ($pressed) { 4.0 } else { 14.0 }    # キーの厚み(押すと薄くなる)
    $top    = if ($pressed) { $m + 10.0 } else { $m }
    $w      = $width - $m * 2
    $faceH  = $height - $m * 2 - 14.0                # 上面の高さ(押しても同じ)

    # 縁取り(黒)
    $outline = New-RoundPath ($m - 4) ($top - 4) ($w + 8) ($faceH + $depth + 8) 20
    $g.FillPath((New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(255, 20, 20, 24))), $outline)
    # 側面(灰)
    $side = New-RoundPath $m ($top + $depth) $w $faceH 16
    $g.FillPath((New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(255, 150, 152, 160))), $side)
    # 上面(白 → 少し灰のグラデーション)
    $face = New-RoundPath $m $top $w $faceH 16
    $rect = New-Object Drawing.RectangleF $m, $top, $w, $faceH
    $grad = New-Object Drawing.Drawing2D.LinearGradientBrush $rect, ([Drawing.Color]::FromArgb(255, 255, 255, 255)), ([Drawing.Color]::FromArgb(255, 222, 224, 230)), 90.0
    $g.FillPath($grad, $face)

    $ink = New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(255, 25, 25, 30))
    if ($arrow -ne "") {
        # 矢印(太い三角)。フォントの矢印は細く小さいので、図形で描く
        $cx = $m + $w / 2.0
        $cy = $top + $faceH / 2.0
        $s  = $faceH * 0.30    # 三角の大きさ(中心から頂点まで)
        switch ($arrow) {
            'Up'    { $pts = @(@($cx, ($cy - $s)), @(($cx + $s * 1.1), ($cy + $s * 0.7)), @(($cx - $s * 1.1), ($cy + $s * 0.7))) }
            'Down'  { $pts = @(@($cx, ($cy + $s)), @(($cx - $s * 1.1), ($cy - $s * 0.7)), @(($cx + $s * 1.1), ($cy - $s * 0.7))) }
            'Left'  { $pts = @(@(($cx - $s), $cy), @(($cx + $s * 0.7), ($cy - $s * 1.1)), @(($cx + $s * 0.7), ($cy + $s * 1.1))) }
            'Right' { $pts = @(@(($cx + $s), $cy), @(($cx - $s * 0.7), ($cy + $s * 1.1)), @(($cx - $s * 0.7), ($cy - $s * 1.1))) }
        }
        $points = [Drawing.PointF[]]($pts | ForEach-Object { New-Object Drawing.PointF ([single]$_[0]), ([single]$_[1]) })
        $g.FillPolygon($ink, $points)
    }
    else {
        # 文字
        $font = [Drawing.Font]::new("Segoe UI", [single]$fontSize, [Drawing.FontStyle]::Bold, [Drawing.GraphicsUnit]::Pixel)
        $fmt = New-Object Drawing.StringFormat
        $fmt.Alignment = 'Center'; $fmt.LineAlignment = 'Center'
        $g.DrawString($label, $font, $ink, $rect, $fmt)
    }

    $g.Dispose()
    $bmp.Save((Join-Path $OutDir $file), [Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
}

# 作るキー(1文字のキー)
foreach ($k in 'E', 'W', 'A', 'S', 'D') {
    if (-not (Test-Make $k)) { continue }
    New-Key $k "Key_$k.png" 112 $false 58
    New-Key $k "Key_${k}_Down.png" 112 $true 58
}
# 矢印キー(Key_Down_Down.png は「↓キーを押した形」)
foreach ($k in 'Up', 'Down', 'Left', 'Right') {
    if (-not (Test-Make $k)) { continue }
    New-Key '' "Key_$k.png" 112 $false 58 $k
    New-Key '' "Key_${k}_Down.png" 112 $true 58 $k
}
# 横長のキー
if (Test-Make 'Space') {
    New-Key 'Space' 'Key_Space.png' 232 $false 40
    New-Key 'Space' 'Key_Space_Down.png' 232 $true 40
}

Get-ChildItem $OutDir | Select-Object Name, Length
