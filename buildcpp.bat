@echo off

IF NOT EXIST .\build mkdir .\build
pushd .\build
g++ -DSLOW_MODE=1 -DDEVELOPMENT=1 -gdwarf-2 ..\src\win32\win32_handmade.cpp -o handmade -luser32 -lgdi32
popd
