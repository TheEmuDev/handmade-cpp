@echo off

IF NOT EXIST .\build mkdir .\build
pushd .\build
g++ -gdwarf-2 ..\src\win32\win32_handmade2.cpp -o handmade2 -luser32 -lgdi32 -lole32
popd
