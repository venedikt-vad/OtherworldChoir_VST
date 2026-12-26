$ErrorActionPreference = 'Stop'
try {
    $modulePath = 'OtherworldChoir.vst3\Contents\x86_64-win\OtherworldChoir.vst3'
    $source = Join-Path $PSScriptRoot "build-release\out\$modulePath"
    if (!(Test-Path -LiteralPath $source -PathType Leaf)) {
        throw 'Release build not found. Build the OtherworldChoir-vst3 Release target first.'
    }
    $identity = [Security.Principal.WindowsIdentity]::GetCurrent()
    $principal = [Security.Principal.WindowsPrincipal]::new($identity)
    if (!$principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
        $powershell = Join-Path $PSHOME 'powershell.exe'
        $arguments = "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`""
        $child = Start-Process -FilePath $powershell -ArgumentList $arguments -Verb RunAs -Wait -PassThru
        if ($child.ExitCode -ne 0) { throw 'Installation failed. Close FL Studio and try again.' }
        Write-Host 'OtherworldChoir installed. Run Find installed plugins in FL Studio.'
        exit 0
    }
    $common = if ($env:CommonProgramW6432) { $env:CommonProgramW6432 } else { [Environment]::GetFolderPath('CommonProgramFiles') }
    $destination = Join-Path (Join-Path $common 'VST3') $modulePath
    [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($destination))
    Copy-Item -LiteralPath $source -Destination $destination -Force
    Write-Host "Installed: $destination"
} catch {
    Write-Error $_ -ErrorAction Continue
    exit 1
}
