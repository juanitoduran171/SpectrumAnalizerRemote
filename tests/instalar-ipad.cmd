@echo off
rem Ejecuta instalar-ipad.cmd con scp y ssh falsos y revisa que ordenes salen.
setlocal
set "T=%RUNNER_TEMP%\prueba ipad"
mkdir "%T%\bin"
copy ipad\instalar-ipad.cmd "%T%" >nul
echo x> "%T%\com.estudio.sevenphases_0.3.0_iphoneos-arm (1).deb"
(echo #include ^<stdio.h^>
echo int main^(int c,char**v^){FILE*f=fopen^("log.txt","a"^);for^(int i=0;i^<c;i++^)fprintf^(f,"[%%s]",v[i]^);fprintf^(f,"\n"^);return 0;}) > "%T%\f.c"
gcc "%T%\f.c" -o "%T%\bin\scp.exe" || exit /b 1
copy "%T%\bin\scp.exe" "%T%\bin\ssh.exe" >nul
set "PATH=%T%\bin;%PATH%"
(echo 1& echo 10.0.0.5& echo.) > "%T%\in1.txt"
(echo 2& echo 10.0.0.5& echo.) > "%T%\in2.txt"
cmd /c ""%T%\instalar-ipad.cmd" < "%T%\in1.txt""
cmd /c ""%T%\instalar-ipad.cmd" < "%T%\in2.txt""
type "%T%\log.txt"
findstr /c:"[com.estudio.sevenphases_0.3.0_iphoneos-arm (1).deb][root@10.0.0.5:/var/root/remote-analyzer.deb]" "%T%\log.txt" || exit /b 1
findstr /c:"[root@10.0.0.5][dpkg -i /var/root/remote-analyzer.deb || exit 1; rm -f" "%T%\log.txt" || exit /b 1
findstr /c:"dpkg -r com.estudio.sevenphases]" "%T%\log.txt" || exit /b 1
