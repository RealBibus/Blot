param(
  [string]$PluginDll = (Join-Path $PSScriptRoot '..\build\blot.dll'),
  [string]$Effect = (Join-Path $PSScriptRoot '..\data\blot.effect'),
  [string]$Locale = (Join-Path $PSScriptRoot '..\data\locale\en-US.ini'),
  [string]$Output = (Join-Path $PSScriptRoot '..\release\blot-1.0.0-windows-x64-setup.exe')
)

$ErrorActionPreference = 'Stop'
$csc = 'C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe'
if (-not (Test-Path $csc)) {
  $command = Get-Command csc -ErrorAction SilentlyContinue
  if ($command) {
    $csc = $command.Source
  }
  else {
    throw 'C# compiler not found'
  }
}

foreach ($path in @($PluginDll, $Effect, $Locale, (Join-Path $PSScriptRoot 'BlotSetup.cs'))) {
  if (-not (Test-Path $path)) {
    throw ('Missing file: ' + $path)
  }
}

New-Item -ItemType Directory -Force (Split-Path $Output) | Out-Null

$resources = @(
  @($PluginDll, 'BlotSetup.Resources.blot.dll'),
  @($Effect, 'BlotSetup.Resources.blot.effect'),
  @($Locale, 'BlotSetup.Resources.en-US.ini'),
  @((Join-Path $PSScriptRoot 'installer-bg.png'), 'BlotSetup.Resources.installer-bg.png')
)

$compilerArgs = @(
  '/nologo',
  '/target:winexe',
  '/platform:anycpu',
  '/optimize+',
  '/debug-',
  ('/out:' + $Output),
  ('/win32icon:' + (Join-Path $PSScriptRoot 'installer.ico')),
  ('/win32manifest:' + (Join-Path $PSScriptRoot 'BlotSetup.manifest')),
  '/r:System.dll',
  '/r:System.Drawing.dll',
  '/r:System.Windows.Forms.dll'
)

foreach ($resource in $resources) {
  $compilerArgs += ('/resource:' + $resource[0] + ',' + $resource[1])
}

$compilerArgs += (Join-Path $PSScriptRoot 'BlotSetup.cs')

$process = Start-Process -FilePath $csc -ArgumentList $compilerArgs -Wait -NoNewWindow -PassThru
if ($process.ExitCode -ne 0) {
  throw ('Installer build failed with exit code ' + $process.ExitCode)
}

Get-Item $Output
