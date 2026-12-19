@echo off
rem Build ProtoWitch / ProtoPower models and baked animations. See README.md
setlocal
cd /d %~dp0
set ROOT=%~dp0..\..
set MODELS=%ROOT%\data\Game\Models
set SKEL=%ROOT%\tools\AnimMaker\skeleton_rest.json
if not defined BLENDER set "BLENDER=C:\Program Files\Blender Foundation\Blender 4.3\blender.exe"
if not exist out mkdir out
if exist xtool.log del xtool.log
if not exist xtool\xtool.exe call xtool\build.cmd
cd /d %~dp0

rem Player.fbx is not downloaded by default (.lfsconfig fetchexclude)
for %%F in ("%MODELS%\Player\Player.fbx") do if %%~zF LSS 100000 (
  pushd "%ROOT%"
  git lfs pull -I "**/Models/Player/Player.fbx" -X ""
  popd
)

call :model witch ProtoWitch || exit /b 1
call :model power ProtoPower || exit /b 1

if not exist "%MODELS%\Player\AnimsBaked" mkdir "%MODELS%\Player\AnimsBaked"
for %%n in (Idle Walk HandsThrow ThrowFast HandsLiftup GrabIdle GrabWalk Player_Jump) do (
  xtool\xtool.exe bake "%MODELS%\Player\Player.mv1" "%MODELS%\Player\Anims\%%n.mv1" 1 "%MODELS%\Player\AnimsBaked\%%n.mv1"
)

rem preview images
for %%m in (ProtoWitch ProtoPower) do (
  xtool\xtool.exe view "%MODELS%\%%m\%%m.mv1" - 0 "%~dp0out\%%m_front.png" 0
  xtool\xtool.exe view "%MODELS%\%%m\%%m.mv1" "%MODELS%\Player\AnimsBaked\Walk.mv1" 10 "%~dp0out\%%m_walk.png" 30
)
type xtool.log
exit /b 0

:model
"%BLENDER%" -b --factory-startup --python build_model.py -- "%MODELS%\Player\Player.fbx" %1 "%MODELS%\%2" %2 "%SKEL%" > out\blender_%2.log 2>&1
if not exist "%MODELS%\%2\%2.x" (
  type out\blender_%2.log
  exit /b 1
)
xtool\xtool.exe conv "%MODELS%\%2\%2.x" "%MODELS%\%2\%2.mv1"
del "%MODELS%\%2\%2.x"
exit /b 0
