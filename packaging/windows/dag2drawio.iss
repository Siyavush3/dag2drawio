; Inno Setup 6 script for dag2drawio.
;
; Build:
;   cmake --install build --config Release --prefix dist
;   iscc /DAppVersion=1.0.0 /DArch=x64 /DSourceDir=..\..\dist packaging\windows\dag2drawio.iss
;
; Arch is x64 or x86. SourceDir is the install prefix (it holds bin\, README.md, LICENSE, examples\).
; Paths are relative to this file.

#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#ifndef Arch
  #define Arch "x64"
#endif
#ifndef SourceDir
  #define SourceDir "..\..\dist"
#endif
#ifndef OutputDir
  #define OutputDir "..\..\installer"
#endif

#define AppName "dag2drawio"
#define AppExe "dag2drawio-gui.exe"
#define AppUrl "https://github.com/Siyavush3/dag2drawio"

[Setup]
AppId={{7D2B6C3A-4E51-4F8B-9C1D-2A6E0B5F9D21}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=dag2drawio contributors
AppPublisherURL={#AppUrl}
AppSupportURL={#AppUrl}/issues
AppUpdatesURL={#AppUrl}/releases
DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
LicenseFile={#SourceDir}\LICENSE
OutputDir={#OutputDir}
OutputBaseFilename={#AppName}-{#AppVersion}-setup-{#Arch}
SetupIconFile=..\..\resources\app.ico
UninstallDisplayIcon={app}\bin\{#AppExe}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
; No admin rights needed. The user can still choose "install for all users".
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ChangesEnvironment=yes
ChangesAssociations=yes
#if Arch == "x64"
; Qt 6 needs Windows 10 1809 or newer.
MinVersion=10.0.17763
#else
; The 32-bit build uses Qt 5.15 and works on Windows 7 SP1.
MinVersion=6.1sp1
#endif
VersionInfoVersion={#AppVersion}
VersionInfoProductName={#AppName}
VersionInfoDescription={#AppName} setup
#if Arch == "x64"
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
#endif

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "ru"; MessagesFile: "compiler:Languages\Russian.isl"

[CustomMessages]
en.AddToPath=Add the command line tool to PATH
ru.AddToPath=Добавить программу командной строки в PATH
en.ContextMenu=Add "Document with dag2drawio" to the folder menu in Explorer
ru.ContextMenu=Добавить «Документировать в dag2drawio» в меню папок Проводника
en.ContextMenuText=Document with dag2drawio
ru.ContextMenuText=Документировать в dag2drawio
en.Examples=Examples
ru.Examples=Примеры
en.Readme=Read me
ru.Readme=Описание

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked
Name: "addtopath"; Description: "{cm:AddToPath}"
Name: "contextmenu"; Description: "{cm:ContextMenu}"

[Files]
; The command line tool, the app, Qt libraries and plugins.
Source: "{#SourceDir}\bin\*"; DestDir: "{app}\bin"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#SourceDir}\README.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\README.ru.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\CHANGELOG.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\examples\*"; DestDir: "{app}\examples"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\bin\{#AppExe}"
Name: "{group}\{cm:Examples}"; Filename: "{app}\examples"
Name: "{group}\{cm:Readme}"; Filename: "{#AppUrl}#readme"
Name: "{group}\{cm:UninstallProgram,{#AppName}}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\bin\{#AppExe}"; Tasks: desktopicon

[Registry]
; Right click on a folder.
Root: HKA; Subkey: "Software\Classes\Directory\shell\dag2drawio"; ValueType: string; ValueName: ""; ValueData: "{cm:ContextMenuText}"; Flags: uninsdeletekey; Tasks: contextmenu
Root: HKA; Subkey: "Software\Classes\Directory\shell\dag2drawio"; ValueType: string; ValueName: "Icon"; ValueData: """{app}\bin\{#AppExe}"",0"; Tasks: contextmenu
Root: HKA; Subkey: "Software\Classes\Directory\shell\dag2drawio\command"; ValueType: string; ValueName: ""; ValueData: """{app}\bin\{#AppExe}"" ""%1"""; Tasks: contextmenu
; Right click on the empty space inside a folder.
Root: HKA; Subkey: "Software\Classes\Directory\Background\shell\dag2drawio"; ValueType: string; ValueName: ""; ValueData: "{cm:ContextMenuText}"; Flags: uninsdeletekey; Tasks: contextmenu
Root: HKA; Subkey: "Software\Classes\Directory\Background\shell\dag2drawio"; ValueType: string; ValueName: "Icon"; ValueData: """{app}\bin\{#AppExe}"",0"; Tasks: contextmenu
Root: HKA; Subkey: "Software\Classes\Directory\Background\shell\dag2drawio\command"; ValueType: string; ValueName: ""; ValueData: """{app}\bin\{#AppExe}"" ""%V"""; Tasks: contextmenu

[Run]
Filename: "{app}\bin\{#AppExe}"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent

[Code]
function EnvRoot: Integer;
begin
  if IsAdminInstallMode then Result := HKEY_LOCAL_MACHINE else Result := HKEY_CURRENT_USER;
end;

function EnvKey: string;
begin
  if IsAdminInstallMode then
    Result := 'SYSTEM\CurrentControlSet\Control\Session Manager\Environment'
  else
    Result := 'Environment';
end;

function PathHas(const Paths, Dir: string): Boolean;
begin
  Result := Pos(';' + Uppercase(Dir) + ';', ';' + Uppercase(Paths) + ';') > 0;
end;

procedure AddToPath(const Dir: string);
var
  Paths: string;
begin
  if not RegQueryStringValue(EnvRoot, EnvKey, 'Path', Paths) then Paths := '';
  if PathHas(Paths, Dir) then exit;
  if (Paths <> '') and (Copy(Paths, Length(Paths), 1) <> ';') then Paths := Paths + ';';
  RegWriteExpandStringValue(EnvRoot, EnvKey, 'Path', Paths + Dir);
end;

procedure RemoveFromPath(const Dir: string);
var
  Paths: string;
  P: Integer;
begin
  if not RegQueryStringValue(EnvRoot, EnvKey, 'Path', Paths) then exit;
  Paths := ';' + Paths + ';';
  P := Pos(';' + Uppercase(Dir) + ';', Uppercase(Paths));
  if P = 0 then exit;
  Delete(Paths, P, Length(Dir) + 1);
  Paths := Copy(Paths, 2, Length(Paths) - 2);
  RegWriteExpandStringValue(EnvRoot, EnvKey, 'Path', Paths);
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if (CurStep = ssPostInstall) and WizardIsTaskSelected('addtopath') then
    AddToPath(ExpandConstant('{app}\bin'));
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usPostUninstall then
    RemoveFromPath(ExpandConstant('{app}\bin'));
end;
