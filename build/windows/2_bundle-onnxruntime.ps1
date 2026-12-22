#!/usr/bin/env pwsh
# 2_bundle-onnxruntime.ps1 - Puts an ONNX Runtime which loads into the bundle.
#
# used_by: .github/workflows/windows-installer.yml, after 2_build-gimp-msys2.ps1
# rules:   the one of MSYS2 needs the very version of Abseil it was built with,
#          and MSYS2 updates Abseil alone: then Windows does not load it, and the
#          tools which select objects silently see nothing but colors. The one of
#          Microsoft needs only the Visual C++ runtime. Its version must be the
#          one of the headers GIMPCraft was built with.
#          fails when it does not load: never publish an installer without it
# agent:   claude-opus-5-6 | anthropic | 2026-12-23 | live-selections | created
param (
  [Parameter(Mandatory)] [string] $Bundle,
  [Parameter(Mandatory)] [string] $MsysPrefix
)

$ErrorActionPreference = 'Stop'
$ProgressPreference    = 'SilentlyContinue'

$bin     = Join-Path (Resolve-Path $Bundle) 'bin'
$header  = Get-ChildItem "$MsysPrefix\include" -Recurse -Filter onnxruntime_c_api.h | Select-Object -First 1
$api     = [int] [regex]::Match((Get-Content $header.FullName -Raw), '#define\s+ORT_API_VERSION\s+(\d+)').Groups[1].Value
$version = [regex]::Match((Get-Content "$MsysPrefix\lib\pkgconfig\libonnxruntime.pc" -Raw), '(?m)^Version:\s*([\d.]+)').Groups[1].Value
if (-not $api -or -not $version) { throw 'The version of ONNX Runtime was not found' }

Write-Output "ONNX Runtime $version, API $api"

# Get the one of Microsoft
$name = "onnxruntime-win-x64-$version"
$temp = Join-Path ([IO.Path]::GetTempPath()) $name
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
Invoke-WebRequest "https://github.com/microsoft/onnxruntime/releases/download/v$version/$name.zip" -UseBasicParsing -OutFile "$temp.zip"
Expand-Archive "$temp.zip" $temp -Force

$dll       = "$temp\$name\lib\onnxruntime.dll"
$signature = Get-AuthenticodeSignature $dll
if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch 'O=Microsoft Corporation')
  {
    throw "$dll is not signed by Microsoft: $($signature.Status)"
  }

Remove-Item "$bin\*onnxruntime*.dll"
Copy-Item $dll $bin
Copy-Item "$temp\$name\LICENSE", "$temp\$name\ThirdPartyNotices.txt" (New-Item -ItemType Directory -Force "$bin\..\share\licenses\onnxruntime").FullName

# Not every computer has the Visual C++ runtime
$vs  = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath
$crt = Get-ChildItem "$vs\VC\Redist\MSVC\*\x64\Microsoft.VC*.CRT" -Directory | Sort-Object FullName | Select-Object -Last 1
if (-not $crt) { throw 'The Visual C++ runtime was not found' }
foreach ($file in 'msvcp140.dll', 'msvcp140_1.dll', 'vcruntime140.dll', 'vcruntime140_1.dll')
  {
    Copy-Item "$($crt.FullName)\$file" $bin
  }

# Does it load, without anything from MSYS2, and does it have the API?
$path = $env:PATH
try
  {
    $env:PATH = "$env:SystemRoot\System32"
    @'
import ctypes, os, sys

folder, api = sys.argv[1], int(sys.argv[2])
os.add_dll_directory(folder)
library = ctypes.CDLL(os.path.join(folder, "onnxruntime.dll"))
library.OrtGetApiBase.restype = ctypes.POINTER(ctypes.c_void_p)
get_api = ctypes.CFUNCTYPE(ctypes.c_void_p, ctypes.c_uint32)(library.OrtGetApiBase()[0])
if not get_api(api):
    sys.exit("ONNX Runtime does not have API %d" % api)
print("ONNX Runtime loads")
'@ | Set-Content "$temp.py" -Encoding ascii
    & "$bin\python.exe" "$temp.py" $bin $api
    if ($LASTEXITCODE -ne 0) { throw 'ONNX Runtime does not load' }
  }
finally
  {
    $env:PATH = $path
  }
