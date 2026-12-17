; windows/installer.nsi — el instalador de Ephemerides para Windows 7 en adelante (NSIS 3, se arma en Linux).
; © 2026 Santiago Roland, Sculptor Astro Soft. GNU General Public License, versión 3 o posterior.
;
;   makensis -DSRC=<carpeta del zip de make-app.sh> -DVERSION=0.1-dev -DOUT=ephemerides-win7-setup.exe windows/installer.nsi
;
; (el ícono sale de art/icon/ephemerides.ico; otro con -DICON=)
;
; Instala la carpeta del zip (bin\, etc\, lib\, share\) en «Program Files\Sculptor Observatorium\Ephemerides», con el
; acceso en el grupo «Sculptor Observatorium» del menú Inicio (el mismo nombre que en Linux y los BSD) y, si se elige,
; en el escritorio. Queda en «Agregar o quitar programas». El desinstalador sigue la regla de la familia: borra el
; programa y pregunta si se borran también los archivos de Ephemerides (%LOCALAPPDATA%\ephemerides; por omisión, no);
; nunca toca lo compartido (%LOCALAPPDATA%\sculptor-astro-soft: el idioma y el perfil del observador).

Unicode true
!ifndef SRC
  !error "Falta -DSRC=<carpeta del zip de make-app.sh>"
!endif
!ifndef VERSION
  !define VERSION "0.1-dev"
!endif
!ifndef ICON
  !define ICON "../art/icon/ephemerides.ico"   ; makensis trabaja desde la carpeta del script
!endif
!ifndef OUT
  !define OUT "ephemerides-win7-setup.exe"
!endif

!define APP     "ephemerides"
!define NAME    "Ephemerides"
!define SUITE   "Sculptor Observatorium"
!define VENDOR  "Sculptor Astro Soft"
!define UNKEY   "Software\Microsoft\Windows\CurrentVersion\Uninstall\${SUITE} ${NAME}"   ; la misma clave que usaría el instalador de la suite

Name "${NAME}"
Caption "${NAME} ${VERSION} — ${SUITE}"
OutFile "${OUT}"
InstallDir "$PROGRAMFILES\${SUITE}\${NAME}"
InstallDirRegKey HKLM "${UNKEY}" "InstallLocation"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
BrandingText "${VENDOR}"

!include "MUI2.nsh"
!define MUI_ICON   "${ICON}"
!define MUI_UNICON "${ICON}"
!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_RUN "$INSTDIR\bin\${APP}.exe"

!insertmacro MUI_PAGE_LICENSE "${SRC}\LICENSE.txt"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

; El idioma del sistema; si no está, el primero (inglés).
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "Spanish"
!insertmacro MUI_LANGUAGE "French"
!insertmacro MUI_LANGUAGE "PortugueseBR"

LangString SecApp      ${LANG_ENGLISH}      "${NAME} (required)"
LangString SecApp      ${LANG_SPANISH}      "${NAME} (obligatorio)"
LangString SecApp      ${LANG_FRENCH}       "${NAME} (obligatoire)"
LangString SecApp      ${LANG_PORTUGUESEBR} "${NAME} (obrigatório)"
LangString SecDesk     ${LANG_ENGLISH}      "Desktop shortcut"
LangString SecDesk     ${LANG_SPANISH}      "Acceso en el escritorio"
LangString SecDesk     ${LANG_FRENCH}       "Raccourci sur le bureau"
LangString SecDesk     ${LANG_PORTUGUESEBR} "Atalho na área de trabalho"
LangString AskData     ${LANG_ENGLISH}      "Also delete your ${NAME} files (night plans, downloaded data, settings and cache) in $LOCALAPPDATA\${APP}?$\r$\n$\r$\nThe language and the observer profile shared by the ${SUITE} apps are kept."
LangString AskData     ${LANG_SPANISH}      "¿Borrar también tus archivos de ${NAME} (planes de noche, datos bajados, preferencias y caché) en $LOCALAPPDATA\${APP}?$\r$\n$\r$\nEl idioma y el perfil del observador que comparten las apps de ${SUITE} se conservan."
LangString AskData     ${LANG_FRENCH}       "Supprimer aussi vos fichiers de ${NAME} (plans de nuit, données téléchargées, préférences et cache) dans $LOCALAPPDATA\${APP} ?$\r$\n$\r$\nLa langue et le profil d’observateur partagés par les applis de ${SUITE} sont conservés."
LangString AskData     ${LANG_PORTUGUESEBR} "Apagar também seus arquivos do ${NAME} (planos de noite, dados baixados, preferências e cache) em $LOCALAPPDATA\${APP}?$\r$\n$\r$\nO idioma e o perfil do observador compartilhados pelos apps do ${SUITE} são mantidos."

VIProductVersion "0.1.0.0"
VIAddVersionKey /LANG=${LANG_ENGLISH} "ProductName" "${NAME}"
VIAddVersionKey /LANG=${LANG_ENGLISH} "CompanyName" "${VENDOR}"
VIAddVersionKey /LANG=${LANG_ENGLISH} "FileDescription" "${NAME} ${VERSION} installer"
VIAddVersionKey /LANG=${LANG_ENGLISH} "FileVersion" "${VERSION}"
VIAddVersionKey /LANG=${LANG_ENGLISH} "LegalCopyright" "© 2026 Santiago Roland, ${VENDOR}. GPL v3"

Section "!$(SecApp)" SecMain
  SectionIn RO
  SetShellVarContext all
  ; una versión anterior: se reemplaza entera (las DLL cambian de nombre entre versiones de la pila)
  RMDir /r "$INSTDIR\bin"
  RMDir /r "$INSTDIR\lib"
  RMDir /r "$INSTDIR\share"
  SetOutPath "$INSTDIR"
  File /r "${SRC}\*.*"
  WriteUninstaller "$INSTDIR\uninstall.exe"
  CreateDirectory "$SMPROGRAMS\${SUITE}"
  CreateShortcut "$SMPROGRAMS\${SUITE}\${NAME}.lnk" "$INSTDIR\bin\${APP}.exe"
  WriteRegStr   HKLM "${UNKEY}" "DisplayName"     "${NAME} (${SUITE})"
  WriteRegStr   HKLM "${UNKEY}" "DisplayVersion"  "${VERSION}"
  WriteRegStr   HKLM "${UNKEY}" "Publisher"       "${VENDOR}"
  WriteRegStr   HKLM "${UNKEY}" "URLInfoAbout"    "https://sculptor-astro.net/escritorio/${APP}.html"
  WriteRegStr   HKLM "${UNKEY}" "DisplayIcon"     "$INSTDIR\bin\${APP}.exe"
  WriteRegStr   HKLM "${UNKEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr   HKLM "${UNKEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegDWORD HKLM "${UNKEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNKEY}" "NoRepair" 1
SectionEnd

Section "$(SecDesk)" SecDesktop
  SetShellVarContext all
  CreateShortcut "$DESKTOP\${NAME}.lnk" "$INSTDIR\bin\${APP}.exe"
SectionEnd

Section "Uninstall"
  SetShellVarContext all
  Delete "$SMPROGRAMS\${SUITE}\${NAME}.lnk"
  RMDir  "$SMPROGRAMS\${SUITE}"              ; solo si quedó vacío: puede haber otras apps de la suite
  Delete "$DESKTOP\${NAME}.lnk"
  RMDir /r "$INSTDIR"
  RMDir  "$PROGRAMFILES\${SUITE}"            ; ídem
  DeleteRegKey HKLM "${UNKEY}"
  ; los archivos del usuario que corre el desinstalador; por omisión se conservan
  SetShellVarContext current
  IfFileExists "$LOCALAPPDATA\${APP}\*.*" 0 done
    MessageBox MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2 "$(AskData)" /SD IDNO IDNO done
    RMDir /r "$LOCALAPPDATA\${APP}"
  done:
SectionEnd
