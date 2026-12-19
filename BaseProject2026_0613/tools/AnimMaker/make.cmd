@echo off
rem make_anims.py でアニメーションを作り、.mv1 に変換して data/Game/Models/Player/Anims に置く
cd /d %~dp0
if not exist dxtool\dxtool.exe call dxtool\build.cmd
python make_anims.py out || exit /b 1
for %%n in (Down GetUp Dodge SpecialSlash) do (
  start /wait "" dxtool\dxtool.exe conv %~dp0out\%%n.x %~dp0..\..\data\Game\Models\Player\Anims\%%n.mv1
)
type out\log.txt
