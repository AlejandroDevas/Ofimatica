; Instalador de Mi Ofimática para Windows (Inno Setup 6).
; Lo arma scripts/empaquetar_windows.sh: iscc -DVersion=... -DArq=x64|arm64 -DOrigen=... -DSalida=...
; Se instala sin pedir permisos de administrador (solo para el usuario), salvo
; que se elija "para todos" en el primer diálogo.

#define Nombre "Mi Ofimática"

[Setup]
AppId={{6E7A2C51-3F0B-4B8E-9C4D-0F1A2B3C4D5E}
AppName={#Nombre}
AppVersion={#Version}
AppPublisher=AlejandroDevas
AppPublisherURL=https://github.com/AlejandroDevas/Ofimatica
DefaultDirName={autopf}\Mi Ofimatica
DefaultGroupName={#Nombre}
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
OutputDir={#Salida}
OutputBaseFilename=mi-ofimatica-{#Version}-windows-{#Arq}
SetupIconFile=mi-ofimatica.ico
UninstallDisplayIcon={app}\mi_ofimatica.exe
LicenseFile={#Origen}\LICENSE.txt
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ChangesAssociations=yes
#if Arq == "arm64"
ArchitecturesAllowed=arm64
ArchitecturesInstallIn64BitMode=arm64
#else
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
#endif

[Languages]
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"

[Tasks]
Name: "escritorio"; Description: "Crear un acceso en el escritorio"
Name: "asociar"; Description: "Abrir los documentos ODF (.odt, .ods, .odp) con {#Nombre}"

[Files]
Source: "{#Origen}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs

[Icons]
Name: "{group}\{#Nombre}"; Filename: "{app}\mi_ofimatica.exe"
Name: "{group}\Mi Texto"; Filename: "{app}\mi_ofimatica_texto.exe"
Name: "{group}\Mi Hoja de Cálculo"; Filename: "{app}\mi_ofimatica_calc.exe"
Name: "{group}\Mis Presentaciones"; Filename: "{app}\mi_ofimatica_presenta.exe"
Name: "{group}\Quitar {#Nombre}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#Nombre}"; Filename: "{app}\mi_ofimatica.exe"; Tasks: escritorio

[Registry]
; Siempre en "Abrir con"; como programa predeterminado solo los ODF y si se eligió.
Root: HKA; Subkey: "Software\Classes\MiOfimatica.Texto"; ValueType: string; ValueData: "Documento de texto"; Flags: uninsdeletekey
Root: HKA; Subkey: "Software\Classes\MiOfimatica.Texto\DefaultIcon"; ValueType: string; ValueData: "{app}\mi_ofimatica_texto.exe,0"
Root: HKA; Subkey: "Software\Classes\MiOfimatica.Texto\shell\open\command"; ValueType: string; ValueData: """{app}\mi_ofimatica_texto.exe"" ""%1"""
Root: HKA; Subkey: "Software\Classes\MiOfimatica.Hoja"; ValueType: string; ValueData: "Hoja de cálculo"; Flags: uninsdeletekey
Root: HKA; Subkey: "Software\Classes\MiOfimatica.Hoja\DefaultIcon"; ValueType: string; ValueData: "{app}\mi_ofimatica_calc.exe,0"
Root: HKA; Subkey: "Software\Classes\MiOfimatica.Hoja\shell\open\command"; ValueType: string; ValueData: """{app}\mi_ofimatica_calc.exe"" ""%1"""
Root: HKA; Subkey: "Software\Classes\MiOfimatica.Presentacion"; ValueType: string; ValueData: "Presentación"; Flags: uninsdeletekey
Root: HKA; Subkey: "Software\Classes\MiOfimatica.Presentacion\DefaultIcon"; ValueType: string; ValueData: "{app}\mi_ofimatica_presenta.exe,0"
Root: HKA; Subkey: "Software\Classes\MiOfimatica.Presentacion\shell\open\command"; ValueType: string; ValueData: """{app}\mi_ofimatica_presenta.exe"" ""%1"""
Root: HKA; Subkey: "Software\Classes\.odt\OpenWithProgids"; ValueType: string; ValueName: "MiOfimatica.Texto"; ValueData: ""; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.docx\OpenWithProgids"; ValueType: string; ValueName: "MiOfimatica.Texto"; ValueData: ""; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.md\OpenWithProgids"; ValueType: string; ValueName: "MiOfimatica.Texto"; ValueData: ""; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.txt\OpenWithProgids"; ValueType: string; ValueName: "MiOfimatica.Texto"; ValueData: ""; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.ods\OpenWithProgids"; ValueType: string; ValueName: "MiOfimatica.Hoja"; ValueData: ""; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.xlsx\OpenWithProgids"; ValueType: string; ValueName: "MiOfimatica.Hoja"; ValueData: ""; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.csv\OpenWithProgids"; ValueType: string; ValueName: "MiOfimatica.Hoja"; ValueData: ""; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.odp\OpenWithProgids"; ValueType: string; ValueName: "MiOfimatica.Presentacion"; ValueData: ""; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.pptx\OpenWithProgids"; ValueType: string; ValueName: "MiOfimatica.Presentacion"; ValueData: ""; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.odt"; ValueType: string; ValueData: "MiOfimatica.Texto"; Tasks: asociar
Root: HKA; Subkey: "Software\Classes\.ods"; ValueType: string; ValueData: "MiOfimatica.Hoja"; Tasks: asociar
Root: HKA; Subkey: "Software\Classes\.odp"; ValueType: string; ValueData: "MiOfimatica.Presentacion"; Tasks: asociar

[Run]
Filename: "{app}\mi_ofimatica.exe"; Description: "Abrir {#Nombre}"; Flags: nowait postinstall skipifsilent
