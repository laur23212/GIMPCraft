#!/usr/bin/env pwsh

# Installs GIMPCraft with its installer and lets it update itself, the way it
# does for its users. Meant for a CI machine: it leaves GIMPCraft installed.

param ([Parameter(Mandatory = $true)][string]$Installer,
       [Parameter(Mandatory = $true)][string]$Version,
       [string]$Screenshots = "$PWD\updater-screenshots")

$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $false
$Installer = (Resolve-Path $Installer).Path
$work = "$env:LOCALAPPDATA\GIMPCraft\updates"
$null = New-Item $Screenshots, $work -ItemType Directory -Force

function Assert ($condition, [string]$message)
{
  if (-not $condition) { throw "(ERROR): $message" }
  Write-Output "(INFO): OK: $message"
}

function Wait-For ([scriptblock]$condition, [int]$seconds, [string]$message)
{
  $clock = [System.Diagnostics.Stopwatch]::StartNew()
  while (-not (& $condition))
    {
      if ($clock.Elapsed.TotalSeconds -gt $seconds)
        {
          Save-Screen 'timeout'
          Get-ChildItem $work | Out-Host
          Get-Process | Where-Object { $_.Name -match 'gimp|powershell|Setup' } | Out-Host
          throw "(ERROR): $message ($seconds seconds passed)"
        }
      Start-Sleep -Milliseconds 500
    }
  Write-Output "(INFO): OK: $message, after $([int]$clock.Elapsed.TotalSeconds) seconds"
}

function Save-Screen ([string]$name)
{
  try
    {
      Add-Type -AssemblyName System.Windows.Forms, System.Drawing
      $bounds = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
      $bitmap = New-Object System.Drawing.Bitmap $bounds.Width, $bounds.Height
      $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
      $graphics.CopyFromScreen($bounds.Location, [System.Drawing.Point]::Empty, $bounds.Size)
      $bitmap.Save("$Screenshots\$name.png")
    }
  catch { Write-Output "(WARNING): no screenshot: $_" }
}

function Get-Helper
{
  Get-CimInstance Win32_Process -Filter "Name = 'powershell.exe'" |
    Where-Object { $_.CommandLine -like '*install-update.ps1*' }
}

# Pretends that this file was offered as version 999.0.0 and downloaded.
function Set-Downloaded ([string]$file)
{
  $sha256 = (Get-FileHash $file -Algorithm SHA256).Hash.ToLower()
  $state = "[updater]", "last-run-version=$Version", "version=999.0.0", "notes=Test",
           "asset-name=GIMPCraft-Setup-999.0.0-x64.exe", "asset-sha256=$sha256",
           "staged-path=$($file -replace '\\', '/')", "install-on-exit=true"
  [System.IO.File]::WriteAllText("$work\state", ($state -join "`n") + "`n")
  Remove-Item "$work\install-result", "$work\started-ok" -Force -ErrorAction SilentlyContinue
}


# 1. INSTALL
$log = "$Screenshots\setup.log"
$setup = Start-Process $Installer -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', '/CURRENTUSER', "/LOG=`"$log`"" -PassThru
$null = $setup.Handle
$setup.WaitForExit()
Assert ($setup.ExitCode -eq 0) "the installer works (exit code $($setup.ExitCode))"
$key = Get-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\GIMPCraft_is1'
Assert ($key.DisplayName -eq "GIMPCraft $Version") "Windows knows it as '$($key.DisplayName)'"
Assert ($key.DisplayVersion -eq "$Version.0") "with version $($key.DisplayVersion)"
$dir = $key.InstallLocation.TrimEnd('\')
$gimp = (Get-ChildItem "$dir\bin\gimp-?.*.exe" | Where-Object { $_.Name -notlike '*console*' } | Select-Object -First 1).FullName
$console = (Get-ChildItem "$dir\bin\gimp-console-*.exe" | Select-Object -First 1).FullName
& $console --version | Out-Host
Assert ($LASTEXITCODE -eq 0) 'GIMP starts'

# There is nothing to look for on GitHub during this test.
$gimpVersion = [regex]::Match($gimp, 'gimp-(\d+\.\d+)\.exe$').Groups[1].Value
$null = New-Item "$env:APPDATA\GIMP\$gimpVersion" -ItemType Directory -Force
[System.IO.File]::WriteAllText("$env:APPDATA\GIMP\$gimpVersion\gimprc", "(check-updates no)`n")

# The templates open, with their pictures. An installed version has only their previews,
# it downloads the rest from this repository when somebody uses one.
$env:TEMPLATES_RESULT = "$Screenshots\templates.txt"
$env:TEMPLATES_FOLDER = (Resolve-Path "$PSScriptRoot\..\..\..\design-templates").Path
$test = (Resolve-Path "$PSScriptRoot\..\..\..\design-templates\test-open.py").Path -replace '\\', '/'
& $console --no-interface --quit --batch-interpreter=python-fu-eval --batch "exec(open('$test').read())" *> "$Screenshots\templates.log"
$result = if (Test-Path $env:TEMPLATES_RESULT) { (Get-Content $env:TEMPLATES_RESULT -Raw).Trim() } else { 'nothing' }
Assert ($result -like 'TEMPLATES OK*') "the templates open ($result)"


# 2. THE NEW VERSION SAYS THAT IT WORKS
$process = Start-Process $gimp -PassThru
Wait-For { Test-Path "$work\started-ok" } 240 'GIMP says that it has started'
Start-Sleep 3
Save-Screen '1-gimp'
Stop-Process -Id $process.Id -Force
$process.WaitForExit()


# 3. UPDATE WHEN GIMP CLOSES
$staged = "$work\GIMPCraft-Setup-999.0.0-x64.exe"
Copy-Item $Installer $staged
Set-Downloaded $staged
# The installer empties this folder, so the file tells whether it did its work.
Set-Content "$dir\bin\old-version.txt" 'old'
$process = Start-Process $gimp -ArgumentList '--quit' -PassThru
Wait-For { $process.HasExited } 240 'GIMP closes'
Wait-For { Test-Path "$work\install-running" } 30 'the update begins'
$helper = @(Get-Helper)
Assert ($helper.Count -eq 1) 'its helper is at work'
Start-Sleep 5
Save-Screen '2-installing'
# Opening GIMP now must not get in the way.
$process = Start-Process $gimp -PassThru
Wait-For { $process.HasExited } 30 'GIMP does not start during the update'
Wait-For { Test-Path "$work\install-result" } 900 'the update ends'
$result = (Get-Content "$work\install-result" -Raw).Trim()
Assert ($result -eq 'ok') "the update succeeds ($result)"
Start-Sleep 3
Save-Screen '3-done'
Assert (-not (Test-Path "$dir\bin\old-version.txt")) 'the files were replaced'
Assert (Test-Path "$work\previous\bin\old-version.txt") 'the replaced version was kept'
Assert (-not (Test-Path $staged)) 'the downloaded installer was removed'
@(Get-Helper) | ForEach-Object { Stop-Process -Id $_.ProcessId -Force }
Remove-Item "$work\install-running", "$work\install-window" -Force -ErrorAction SilentlyContinue


# 4. A VERSION WHICH DOES NOT START IS REPLACED BY THE ONE BEFORE
# This "installer" puts a program which stops at once in the place of GIMP.
$fake = "$work\GIMPCraft-Setup-999.0.0-x64.exe"
$source = @"
using System.IO;
public static class Fake {
  public static int Main(string[] args) {
    string self = System.Reflection.Assembly.GetExecutingAssembly().Location;
    if (Path.GetFileName(self).StartsWith("GIMPCraft-Setup"))
      File.Copy(self, @"$gimp", true);
    return 0;
  }
}
"@
$csc = "$env:SystemRoot\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
[System.IO.File]::WriteAllText("$work\fake.cs", $source)
& $csc /nologo /target:winexe "/out:$fake" "$work\fake.cs" | Out-Host
Assert (Test-Path $fake) 'the broken version is made'
$good = (Get-FileHash $gimp).Hash
Set-Downloaded $fake
Remove-Item "$work\install-settings.json" -Force
$process = Start-Process $gimp -ArgumentList '--quit' -PassThru
Wait-For { $process.HasExited } 240 'GIMP closes'
# The window waits for a click, so go on without it.
Wait-For { Test-Path "$work\install-settings.json" } 30 'the update begins'
@(Get-Helper) | ForEach-Object { Stop-Process -Id $_.ProcessId -Force }
Remove-Item "$work\install-running", "$work\install-window", "$work\install-result" -Force -ErrorAction SilentlyContinue
Assert ((Get-FileHash $gimp).Hash -eq $good) 'the good version is still there'
$settings = Get-Content "$work\install-settings.json" -Raw | ConvertFrom-Json
$settings.relaunch = $true
[System.IO.File]::WriteAllText("$work\install-settings.json", ($settings | ConvertTo-Json -Depth 5))
$helper = Start-Process powershell.exe -PassThru -ArgumentList '-NoProfile', '-Sta', '-ExecutionPolicy', 'Bypass', '-File', "`"$work\install-update.ps1`"", '-Settings', "`"$work\install-settings.json`"", '-NoWindow'
Wait-For { $helper.HasExited } 600 'the update ends'
$result = if (Test-Path "$work\install-result") { (Get-Content "$work\install-result" -Raw).Trim() } else { 'read by GIMP' }
Assert ($result -in 'rolledback', 'read by GIMP') "the broken version was noticed ($result)"
Assert ((Get-FileHash $gimp).Hash -eq $good) 'the previous version is back'
Wait-For { Test-Path "$work\started-ok" } 240 'and it starts'
Start-Sleep 5
Save-Screen '4-rolled-back'
Get-Process | Where-Object { $_.Path -eq $gimp } | Stop-Process -Force
Write-Output '(INFO): the updater works'
