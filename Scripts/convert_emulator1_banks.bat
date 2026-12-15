@echo off
setlocal
pushd "D:\desarrollos\ABDSynths\ABDNeuModMakr"
call npx tsx scripts/convert-emulator1-library.ts %*
set "EXIT_CODE=%ERRORLEVEL%"
popd
if "%~1"=="" pause
exit /b %EXIT_CODE%
