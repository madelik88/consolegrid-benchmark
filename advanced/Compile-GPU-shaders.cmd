@echo off
setlocal
cd /d "%~dp0"
set "KIT=%ProgramFiles(x86)%\Windows Kits\10\bin"
set "FXC="
set "DXC="
for /f "delims=" %%V in ('dir /b /ad /o-n "%KIT%\10.*" 2^>nul') do call :find "%%V"
if defined FXC goto fxc
echo FXC not found. SM5 shaders skipped.
goto dxc
:fxc
echo FXC: "%FXC%"
"%FXC%" /nologo /O3 /T cs_5_1 /E main /D Q4=0 /D SM6=0 /Fo quant8_sm5.cso shaders\quant_gemv.hlsl
if errorlevel 1 del /q quant8_sm5.cso 2>nul
"%FXC%" /nologo /O3 /T cs_5_1 /E main /D Q4=1 /D SM6=0 /Fo quant4_sm5.cso shaders\quant_gemv.hlsl
if errorlevel 1 del /q quant4_sm5.cso 2>nul
:dxc
if not defined DXC goto finish
echo DXC: "%DXC%"
"%DXC%" -O3 -T cs_6_4 -E main -D Q4=0 -D SM6=1 -Fo quant8_sm6.cso shaders\quant_gemv.hlsl
if errorlevel 1 del /q quant8_sm6.cso 2>nul
"%DXC%" -O3 -T cs_6_4 -E main -D Q4=1 -D SM6=1 -Fo quant4_sm6.cso shaders\quant_gemv.hlsl
if errorlevel 1 del /q quant4_sm6.cso 2>nul
"%DXC%" -O3 -T cs_6_4 -E main -Fo quant_chain_sm6.cso shaders\quant_chain.hlsl
if errorlevel 1 del /q quant_chain_sm6.cso 2>nul
"%DXC%" -O3 -T cs_6_4 -E main -Fo classifier_top_sm6.cso shaders\classifier_top.hlsl
if errorlevel 1 del /q classifier_top_sm6.cso 2>nul
"%DXC%" -O3 -T cs_6_4 -E main -Fo classifier_group32_sm6.cso shaders\classifier_group32.hlsl
if errorlevel 1 del /q classifier_group32_sm6.cso 2>nul
"%DXC%" -O3 -T cs_6_4 -E main -Fo classifier_reduce_sm6.cso shaders\classifier_reduce.hlsl
if errorlevel 1 del /q classifier_reduce_sm6.cso 2>nul
"%DXC%" -O3 -T cs_6_4 -E main -Fo group32_dynamic_sm6.cso shaders\group32_dynamic.hlsl
if errorlevel 1 del /q group32_dynamic_sm6.cso 2>nul
"%DXC%" -O3 -T cs_6_4 -E main -Fo ffn_pack_sm6.cso shaders\ffn_pack.hlsl
if errorlevel 1 del /q ffn_pack_sm6.cso 2>nul
:finish
echo.
echo Available shader files:
dir /b quant*.cso classifier_*_sm6.cso group32_dynamic_sm6.cso ffn_pack_sm6.cso 2>nul
echo If some are missing, the corresponding GPU experiment is skipped.
echo Open ConsoleGrid.vcxproj only after this step.
pause
exit /b
:find
if not defined FXC if exist "%KIT%\%~1\x64\fxc.exe" set "FXC=%KIT%\%~1\x64\fxc.exe"
if not defined DXC if exist "%KIT%\%~1\x64\dxc.exe" set "DXC=%KIT%\%~1\x64\dxc.exe"
exit /b
