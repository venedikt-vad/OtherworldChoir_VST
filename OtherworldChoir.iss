[Setup]
AppId=OtherworldAudio.OtherworldChoir.x64
AppName=OtherworldChoir
AppVersion={#Version}
AppPublisher=Otherworld Audio
DefaultDirName={autopf}\Otherworld Audio\OtherworldChoir
DisableDirPage=yes
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
OutputBaseFilename=OtherworldChoir-{#Version}-Windows-x64-Setup
Compression=lzma2
SolidCompression=yes

[Types]
Name: both; Description: "Both formats"
Name: custom; Description: "Custom installation"; Flags: iscustom

[Components]
Name: vst3; Description: "VST3 (64-bit)"; Types: both
Name: clap; Description: "CLAP (64-bit)"; Types: both

[Files]
Source: "{#VST3File}"; DestDir: "{code:VstRoot}\OtherworldChoir.vst3\Contents\x86_64-win"; Components: vst3; Flags: ignoreversion
Source: "{#ClapFile}"; DestDir: "{code:ClapRoot}"; Components: clap; Flags: ignoreversion

[Code]
var
  VstPage, ClapPage: TInputDirWizardPage;

function FormatPage(AfterID: Integer; FormatName: String): TInputDirWizardPage;
begin
  Result := CreateInputDirPage(AfterID, FormatName + ' folder',
    'Where should Setup install the ' + FormatName + ' plug-in?',
    'Use the standard folder unless your DAW scans a different location.', False, '');
  Result.Add(FormatName + ' scan folder:');
  Result.Values[0] := GetPreviousData(FormatName, ExpandConstant('{commoncf64}\') + FormatName);
end;

procedure InitializeWizard;
begin
  VstPage := FormatPage(wpSelectComponents, 'VST3');
  ClapPage := FormatPage(VstPage.ID, 'CLAP');
end;

function VstRoot(Param: String): String;
begin
  Result := VstPage.Values[0];
end;

function ClapRoot(Param: String): String;
begin
  Result := ClapPage.Values[0];
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result := (CurPageID <> wpSelectComponents) or WizardIsComponentSelected('vst3 or clap');
  if not Result then
    MsgBox('Select at least one plug-in format.', mbInformation, MB_OK);
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := ((PageID = VstPage.ID) and not WizardIsComponentSelected('vst3')) or
            ((PageID = ClapPage.ID) and not WizardIsComponentSelected('clap'));
end;

procedure RegisterPreviousData(PreviousDataKey: Integer);
begin
  SetPreviousData(PreviousDataKey, 'VST3', VstRoot(''));
  SetPreviousData(PreviousDataKey, 'CLAP', ClapRoot(''));
end;
