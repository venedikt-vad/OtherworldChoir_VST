@echo off
setlocal
pushd "%~dp0" || exit /b 1
set "PATH=%PATH%;%ProgramFiles(x86)%\Inno Setup 6;%LOCALAPPDATA%\Programs\Inno Setup 6;%CD%\build-release\inno\tools"
where ISCC.exe >nul 2>&1 || (
  echo Install Inno Setup 6 or add ISCC.exe to PATH.
  goto failed
)
cmake -S . -B build-release -G "Visual Studio 17 2022" -A x64 -DOTHERWORLD_BUILD_PLUGIN=ON -DOTHERWORLD_BUILD_CLAP=ON -DIPLUG_DEPLOY_PLUGINS=OFF %* || goto failed
cmake --build build-release --config Release --target OtherworldInstaller --parallel || goto failed
echo Installer built in "%CD%\build-release\installer"
popd
exit /b 0

:failed
popd
exit /b 1
