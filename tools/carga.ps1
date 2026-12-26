<#
.SYNOPSIS
  Averigua cuantos jugadores aguanta el worldserver, con bots sin graficos
  (docs/arquitectura/prueba-de-carga.md).

.DESCRIPTION
  Servidores propios en este ordenador (puertos 7600 y 7601) y bases de datos
  nuevas: no toca las partidas que haya abiertas. Compila en Release, por la
  cola de tools/turno.ps1, si falta algun programa o con -Compilar. Los demas
  argumentos van a tools/carga.py (--help los lista).

.EXAMPLE
  powershell -ExecutionPolicy Bypass -File tools/carga.ps1
  powershell -ExecutionPolicy Bypass -File tools/carga.ps1 --escenario juntos --escalones 50,75,100 --segundos 20
  powershell -ExecutionPolicy Bypass -File tools/carga.ps1 -Compilar

.NOTES
  Una medida solo vale si nadie mas carga el ordenador: mira la columna
  "CPU ajena" del informe. Mientras mide ocupa el turno de compilar C++.
#>
param([switch]$Compilar)

$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $PSScriptRoot
$Load = Join-Path $Root 'server\out\carga'
if (-not $env:TF_BUILD_DIR) { $env:TF_BUILD_DIR = Join-Path $Load 'build' }
$env:TF_BUILD_TYPE = 'Release'  # en Debug el servidor es varias veces mas lento: no serviria
$Bin = Join-Path $env:TF_BUILD_DIR 'bin'

$programs = 'authserver', 'worldserver', 'tf_loadbots', 'tf_devcert', 'tf_worldmap'
$missing = @($programs | Where-Object { -not (Test-Path (Join-Path $Bin "$_.exe")) })
if ($Compilar -or $missing) {
  & (Join-Path $PSScriptRoot 'turno.ps1') (Join-Path $PSScriptRoot 'server.ps1') build
  if ($LASTEXITCODE -ne 0) { throw 'No compila el servidor.' }
}

$out = Join-Path $Load ('informes\' + (Get-Date -Format 'yyyyMMdd-HHmmss'))
# Con el turno del servidor cogido, nadie compila C++ mientras se mide.
& (Join-Path $PSScriptRoot 'turno.ps1') py -3 (Join-Path $PSScriptRoot 'carga.py') --binarios $Bin --salida $out @args
exit $LASTEXITCODE
