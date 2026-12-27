@echo off
rem Builds the host test with Visual Studio Build Tools (x86, 32-bit like the OP-1 Field's ints).
rem   msvc.bat <open-field module dir> <host_test.cpp> <output exe> <object dir> <common dir>
set VCVARS=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars32.bat
if not exist "%VCVARS%" set VCVARS=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat
call "%VCVARS%" >nul
cl /nologo /std:c++17 /O2 /W3 /EHsc /D_CRT_SECURE_NO_WARNINGS /DOP1F_HOST /I"%~1" /I"%~5" "%~2" /Fe"%~3" /Fo"%~4\\"
