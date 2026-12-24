<#
.SYNOPSIS
  Ejecuta una orden pesada (compilar, tests, Godot) por turnos y con prioridad
  baja, para que varios agentes en paralelo no dejen el ordenador sin memoria.

.DESCRIPTION
  Hay un número fijo de turnos para todo el ordenador, sea cual sea el worktree.
  Cada turno es un archivo abierto en exclusiva: si el proceso muere, el turno
  se libera solo.

.EXAMPLE
  powershell -ExecutionPolicy Bypass -File tools/turno.ps1 tools/server.ps1 test
  powershell -ExecutionPolicy Bypass -File tools/turno.ps1 tools/client.ps1 test
#>
$ErrorActionPreference = 'Stop'
if ($args.Count -lt 1) { Write-Host 'Uso: tools/turno.ps1 <script.ps1 | programa> [argumentos]'; exit 2 }
$slots = if ($env:TF_TURNOS) { [int]$env:TF_TURNOS } else { 2 }
$dir = Join-Path $env:TEMP 'tierras-fantasma-turnos'
New-Item -ItemType Directory -Force $dir | Out-Null

$lock = $null
$waiting = $false
while (-not $lock) {
  for ($i = 1; $i -le $slots -and -not $lock; $i++) {
    try { $lock = [IO.File]::Open((Join-Path $dir "turno-$i"), 'OpenOrCreate', 'ReadWrite', 'None') } catch [IO.IOException] { }
  }
  if (-not $lock) {
    if (-not $waiting) { Write-Host 'Esperando turno...'; $waiting = $true }
    Start-Sleep -Seconds 3
  }
}
$code = 1
try {
  # Los procesos hijos heredan la prioridad baja.
  (Get-Process -Id $PID).PriorityClass = 'BelowNormal'
  if (-not $env:TF_BUILD_JOBS) { $env:TF_BUILD_JOBS = '3' }
  $command = $args[0]
  $rest = @($args | Select-Object -Skip 1)
  $ErrorActionPreference = 'Continue'
  if ($command -like '*.ps1') { & powershell -NoProfile -ExecutionPolicy Bypass -File $command @rest }
  else { & $command @rest }
  $code = $LASTEXITCODE
} finally {
  $lock.Dispose()
}
exit $code
