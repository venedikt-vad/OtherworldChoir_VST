[Setup]
AppId=OtherworldAudio.OtherworldChoir.x64
AppName=OtherworldChoir
AppVersion={#Version}
AppPublisher=VVAD
VersionInfoCompany=VVAD
VersionInfoVersion={#Version}
; Retain the existing install path and AppId for upgrades.
DefaultDirName={autopf}\Otherworld Audio\OtherworldChoir
DisableDirPage=yes
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
DisableWelcomePage=no
WizardImageFile={#ArtworkDir}\Wizard.png
WizardSmallImageFile={#ArtworkDir}\WizardBadge.png
SetupIconFile={#ArtworkDir}\Setup.ico
LicenseFile=LICENSE.txt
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
Source: "LICENSE.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "THIRD-PARTY-NOTICES.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#VST3File}"; DestDir: "{code:VstRoot}\OtherworldChoir.vst3\Contents\x86_64-win"; Components: vst3; Flags: ignoreversion
Source: "{#ClapFile}"; DestDir: "{code:ClapRoot}"; Components: clap; Flags: ignoreversion

[Code]
const
  IceBlue = $FFF7F2; // TColor stores BGR, matching plugin #F2F7FF.
  SlateInk = $594E43;
  SPI_GETHIGHCONTRAST = $0042;
  HCF_HIGHCONTRASTON = $0001;
  BM_CLICK = $00F5;

type
  THighContrast = record
    Size, Flags: Cardinal;
    Scheme: HWND; // Pointer-sized slot; we only read Flags.
  end;

var
  VstPage, ClapPage: TInputDirWizardPage;
  VstCheck, ClapCheck: TNewCheckBox;
  VstDiamond, ClapDiamond: TBitmapImage;
  SyncingChecks: Boolean;

function QueryHighContrast(Action, Size: Cardinal; var Value: THighContrast;
  Flags: Cardinal): Boolean;
  external 'SystemParametersInfoW@user32.dll stdcall';

function UseNativePicker: Boolean;
var
  Settings: THighContrast;
begin
  Settings.Size := SizeOf(Settings);
  Result := not QueryHighContrast(SPI_GETHIGHCONTRAST, Settings.Size, Settings, 0) or
    ((Settings.Flags and HCF_HIGHCONTRASTON) <> 0);
end;

procedure DrawDiamond(Image: TBitmapImage; Checked: Boolean);
var
  Mid, Radius, Y, Extent: Integer;
  Canvas: TCanvas;
begin
  Image.Bitmap.Width := Image.Width;
  Image.Bitmap.Height := Image.Height;
  Canvas := Image.Bitmap.Canvas;
  Canvas.Brush.Color := PageFromID(wpSelectComponents).SurfaceColor;
  Canvas.Pen.Style := psClear;
  Canvas.Rectangle(0, 0, Image.Width, Image.Height);
  Canvas.Pen.Style := psSolid;
  Canvas.Pen.Color := SlateInk;
  Canvas.Pen.Width := ScaleX(1);
  Mid := Image.Width div 2;
  Radius := Mid - ScaleX(2);
  if Checked then begin
    for Y := -Radius to Radius do begin
      if Y < 0 then Extent := Radius + Y else Extent := Radius - Y;
      Canvas.MoveTo(Mid - Extent, Mid + Y);
      Canvas.LineTo(Mid + Extent + 1, Mid + Y);
    end;
  end else begin
    Canvas.MoveTo(Mid, Mid - Radius);
    Canvas.LineTo(Mid + Radius, Mid);
    Canvas.LineTo(Mid, Mid + Radius);
    Canvas.LineTo(Mid - Radius, Mid);
    Canvas.LineTo(Mid, Mid - Radius);
  end;
  Image.Invalidate;
end;

procedure ApplyFormatChecks;
var
  Vst, Clap: String;
begin
  if SyncingChecks then
    Exit;
  Vst := 'vst3';
  Clap := 'clap';
  if not VstCheck.Checked then Vst := '!' + Vst;
  if not ClapCheck.Checked then Clap := '!' + Clap;
  WizardSelectComponents(Vst + ',' + Clap);
  // Keep Inno's saved setup type consistent with the hidden component list.
  if VstCheck.Checked and ClapCheck.Checked then
    WizardForm.TypesCombo.ItemIndex := 0
  else
    WizardForm.TypesCombo.ItemIndex := 1;
  DrawDiamond(VstDiamond, VstCheck.Checked);
  DrawDiamond(ClapDiamond, ClapCheck.Checked);
end;

procedure FormatCheckClick(Sender: TObject);
begin
  ApplyFormatChecks;
end;

procedure DiamondClick(Sender: TObject);
var
  Check: TNewCheckBox;
begin
  if Sender = VstDiamond then Check := VstCheck else Check := ClapCheck;
  WizardForm.ActiveControl := Check;
  SendMessage(Check.Handle, BM_CLICK, 0, 0);
end;

procedure CreateFormatCheck(Caption: String; Top: Integer;
  var Check: TNewCheckBox; var Diamond: TBitmapImage);
var
  Page: TNewNotebookPage;
  Clip: TPanel;
  RowHeight, GlyphSize: Integer;
begin
  Page := WizardForm.SelectComponentsPage;
  RowHeight := ScaleY(28);
  GlyphSize := ScaleX(18);
  Diamond := TBitmapImage.Create(WizardForm);
  Diamond.Parent := Page;
  Diamond.AutoSize := False;
  Diamond.SetBounds(0, Top + (RowHeight - GlyphSize) div 2, GlyphSize, GlyphSize);
  Diamond.OnClick := @DiamondClick;

  // Keep a real Windows checkbox (focus, Space, and accessibility state).
  // Its square sits on the right, outside this clipping panel; the diamond
  // on the left is just the visual indicator and an additional click target.
  Clip := TPanel.Create(WizardForm);
  Clip.Parent := Page;
  Clip.BevelOuter := bvNone;
  Clip.Color := PageFromID(wpSelectComponents).SurfaceColor;
  Clip.SetBounds(ScaleX(24), Top, ScaleX(168), RowHeight);
  Check := TNewCheckBox.Create(WizardForm);
  Check.Parent := Clip;
  Check.Alignment := taLeftJustify;
  Check.Caption := Caption;
  Check.SetBounds(0, 0, Clip.Width + ScaleX(32), RowHeight);
  Check.TabStop := True;
  Check.OnClick := @FormatCheckClick;
end;

procedure InitializeFormatPicker;
var
  Top: Integer;
begin
  if UseNativePicker then
    Exit;
  WizardForm.MainPanel.Color := IceBlue;
  WizardForm.MainPanel.ParentBackground := False;
  WizardForm.WizardSmallBitmapImage.BackColor := IceBlue;
  WizardForm.TypesCombo.Hide;
  WizardForm.ComponentsList.Hide;
  WizardForm.SelectComponentsLabel.Caption := 'Choose the plug-in formats to install.';
  WizardForm.AdjustLabelHeight(WizardForm.SelectComponentsLabel);
  Top := WizardForm.SelectComponentsLabel.Top + WizardForm.SelectComponentsLabel.Height + ScaleY(12);
  CreateFormatCheck('VST3 (64-bit)', Top, VstCheck, VstDiamond);
  CreateFormatCheck('CLAP (64-bit)', Top + ScaleY(34), ClapCheck, ClapDiamond);
end;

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
  InitializeFormatPicker;
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  if (CurPageID <> wpSelectComponents) or (VstCheck = nil) then
    Exit;
  // Inno initializes the component list from previous installs and /COMPONENTS.
  SyncingChecks := True;
  try
    VstCheck.Checked := WizardIsComponentSelected('vst3');
    ClapCheck.Checked := WizardIsComponentSelected('clap');
  finally
    SyncingChecks := False;
  end;
  DrawDiamond(VstDiamond, VstCheck.Checked);
  DrawDiamond(ClapDiamond, ClapCheck.Checked);
  if VstCheck.CanFocus then
    WizardForm.ActiveControl := VstCheck;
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
