@echo off
rem Instala o desinstala Remote Analyzer en el iPad por SSH.
rem Deja este archivo en la misma carpeta que el .deb y abrelo con doble clic.
setlocal
title Remote Analyzer - iPad
pushd "%~dp0"
set "SSHOPT=-oHostKeyAlgorithms=+ssh-rsa -oConnectTimeout=10"

where scp >nul 2>nul
if errorlevel 1 goto nossh

echo.
echo   REMOTE ANALYZER - iPad
echo.
echo   1. Instalar o actualizar
echo   2. Desinstalar
echo.
set "OP="
set /p "OP=Elige 1 o 2: "
if "%OP%"=="1" goto ask
if "%OP%"=="2" goto ask
echo Opcion no valida.
goto end

:ask
echo.
echo La IP sale en el iPad en Ajustes, Wi-Fi, boton (i).
set "IP="
set /p "IP=IP del iPad: "
if not defined IP goto ask
echo.
echo Deja el iPad encendido y desbloqueado. La clave de root no se ve al escribirla.
echo Si pregunta "Are you sure you want to continue connecting", escribe yes.
echo.
if "%OP%"=="2" goto remove

set "DEB="
for /f "delims=" %%f in ('dir /b /o:d "com.estudio.sevenphases_*.deb" 2^>nul') do set "DEB=%%f"
if not defined DEB goto nodeb
echo Archivo: %DEB%
echo.
echo [1 de 2] Copiando...
scp -O %SSHOPT% "%DEB%" root@%IP%:/var/root/remote-analyzer.deb
if errorlevel 1 goto fail
echo.
echo [2 de 2] Instalando...
ssh %SSHOPT% root@%IP% "dpkg -i /var/root/remote-analyzer.deb || exit 1; rm -f /var/root/remote-analyzer.deb; killall SevenPhases 2>/dev/null; exit 0"
if errorlevel 1 goto fail
echo.
echo LISTO. Abre Remote Analyzer en el iPad.
goto end

:remove
ssh %SSHOPT% root@%IP% "killall SevenPhases 2>/dev/null; dpkg -r com.estudio.sevenphases"
if errorlevel 1 goto fail
echo.
echo LISTO. La app ya no esta en el iPad.
goto end

:nodeb
echo No encuentro el .deb. Ponlo en esta carpeta:
echo %CD%
goto end

:nossh
echo Falta el cliente OpenSSH de Windows.
echo Se agrega en Configuracion, Caracteristicas opcionales, Cliente OpenSSH.
goto end

:fail
echo.
echo NO SE COMPLETO. Copia el mensaje de arriba para revisarlo.

:end
echo.
popd
pause
