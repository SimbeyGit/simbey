@echo off
setlocal
for %%I in ("%~dp0..\..\..\..") do set "QF_ROOT=%%~fI"
set "QF_OUT=%QF_ROOT%\tests\results\WebBrowserSpike"
set "QF_VC_ARCH=x86"
set "QF_LIB_ARCH="
if /i "%~1"=="x64" (
	set "QF_VC_ARCH=x86_amd64"
	set "QF_LIB_ARCH=\x64"
	set "QF_OUT=%QF_ROOT%\tests\results\WebBrowserSpike\x64"
)
if not exist "%QF_OUT%" mkdir "%QF_OUT%"
call "%ProgramFiles(x86)%\Microsoft Visual Studio 9.0\VC\vcvarsall.bat" %QF_VC_ARCH% >nul
if errorlevel 1 exit /b 1
set "QF_SDK=%ProgramFiles(x86)%\Microsoft SDKs\Windows\v7.0A"
if exist "%QF_SDK%\Include\MsHtml.h" (
	set "INCLUDE=%QF_SDK%\Include;%INCLUDE%"
	set "LIB=%QF_SDK%\Lib%QF_LIB_ARCH%;%LIB%"
)
pushd "%QF_OUT%"
set "QF_QVM=%QF_ROOT%\tests\platform\QuadooScript\TestSupport\QVM"
set "QF_FORMS=%QF_ROOT%\platform\QuadooForm\QuadooForm"
cl /nologo /W3 /MD /Ox /Gy /D_CHECK_REPORT_ERROR /DQVM_AUTO_COM /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0601 /I"%QF_ROOT%\shared" /I"%QF_ROOT%\platform\JSON" /I"%QF_ROOT%\platform\SimbeyCore" /I"%QF_ROOT%\platform\SIF" /I"%QF_ROOT%\platform\QuadooScript" /I"%QF_ROOT%\platform\QuadooUI\QuadooUI" /I"%QF_QVM%" /I"%QF_FORMS%" "%~dp0Probe.cpp" "%QF_ROOT%\platform\QuadooUI\QuadooUI\DocObjHost.cpp" "%QF_ROOT%\shared\library\core\Assert.cpp" "%QF_ROOT%\shared\library\core\BaseUnknown.cpp" "%QF_ROOT%\shared\library\core\CoreDefs.cpp" "%QF_FORMS%\Events.cpp" /link /OUT:WebBrowserSpike.exe /OPT:REF /LIBPATH:"%QF_ROOT%\target\lib\release%QF_LIB_ARCH%" ole32.lib oleaut32.lib urlmon.lib uuid.lib user32.lib ws2_32.lib shlwapi.lib QuadooForm.lib QuadooVM.lib QuadooParser.lib JSON.lib SimbeyCore.lib QuadooApplicationHostTests.lib
set "QF_STATUS=%ERRORLEVEL%"
if "%QF_STATUS%"=="0" (
	for %%I in (QuadooForm QuadooVM QuadooParser JSON SimbeyCore) do copy /y "%QF_ROOT%\target\release%QF_LIB_ARCH%\%%I.dll" "%QF_OUT%\" >nul
)
popd
exit /b %QF_STATUS%
