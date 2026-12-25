<#
.SYNOPSIS
  Configura, compila, prueba y ejecuta el servidor de Tierras Fantasma en Windows.

.EXAMPLE
  powershell -ExecutionPolicy Bypass -File tools/server.ps1 build
  powershell -ExecutionPolicy Bypass -File tools/server.ps1 test
  powershell -ExecutionPolicy Bypass -File tools/server.ps1 run worldserver -- --run-seconds 3
#>
# Script simple (sin [CmdletBinding]) a propósito: así los argumentos que no
# reconoce, como --run-seconds, llegan intactos en $args y se pasan al servidor.
param(
  [string]$Command,
  [string]$Target = 'worldserver'
)

$ErrorActionPreference = 'Stop'
$Rest = @($args)
$Config = if ($env:TF_BUILD_TYPE) { $env:TF_BUILD_TYPE } else { 'Debug' }
if ($Command -notin @('configure', 'build', 'test', 'run')) {
  Write-Host 'Uso: tools/server.ps1 configure|build|test|run [authserver|worldserver] [-- argumentos del servidor]'
  exit 2
}
$Root = Split-Path -Parent $PSScriptRoot
$Src = Join-Path $Root 'server'
# TF_BUILD_DIR: otra carpeta de compilación (el bucle de calidad compila aparte,
# para no chocar con unos servidores abiertos desde server/build).
$Build = if ($env:TF_BUILD_DIR) { $env:TF_BUILD_DIR } else { Join-Path $Src 'build' }

function Import-MsvcEnv {
  if (Get-Command cl.exe -ErrorAction SilentlyContinue) { return }
  $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
  if (-not (Test-Path $vswhere)) { throw 'No se encuentra vswhere.exe: instala las Build Tools de Visual Studio con C++.' }
  $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
  if (-not $vs) { throw 'No hay ninguna instalación de Visual Studio con las herramientas de C++.' }
  $vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
  # vcvars64.bat busca vswhere.exe en el PATH; sin esto imprime un aviso.
  $env:PATH = "$(Split-Path $vswhere);$env:PATH"
  # Ejecuta vcvars64 y copia su entorno a esta sesión de PowerShell.
  cmd /c "`"$vcvars`" >nul && set" | ForEach-Object {
    if ($_ -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($Matches[1])" -Value $Matches[2] }
  }
}

function Invoke-Configure {
  Import-MsvcEnv
  cmake -S $Src -B $Build -G Ninja "-DCMAKE_BUILD_TYPE=$Config"
  if ($LASTEXITCODE -ne 0) { throw 'Falló la configuración de CMake.' }
}

function Invoke-Build {
  if (-not (Test-Path (Join-Path $Build 'build.ninja'))) { Invoke-Configure } else { Import-MsvcEnv }
  # TF_BUILD_JOBS: limita los trabajos en paralelo (el compilador se queda sin memoria).
  $jobs = @(); if ($env:TF_BUILD_JOBS) { $jobs = @('--parallel', $env:TF_BUILD_JOBS) }
  cmake --build $Build @jobs
  if ($LASTEXITCODE -ne 0) { throw 'Falló la compilación.' }
}

switch ($Command) {
  'configure' { Invoke-Configure }
  'build' { Invoke-Build }
  'test' {
    Invoke-Build
    # TF_TEST_JOBS: cuántos procesos de tests a la vez.
    $testJobs = if ($env:TF_TEST_JOBS) { $env:TF_TEST_JOBS } else { 4 }
    ctest --test-dir $Build --output-on-failure --parallel $testJobs
    exit $LASTEXITCODE
  }
  'run' {
    Invoke-Build
    $exe = Join-Path $Build "bin\$Target.exe"
    if (-not (Test-Path $exe)) { throw "No existe $exe (objetivos: authserver, worldserver)." }
    $runArgs = @($Rest | Where-Object { $_ -ne '--' })
    Push-Location (Split-Path $exe)
    try { & $exe @runArgs; exit $LASTEXITCODE } finally { Pop-Location }
  }
}
