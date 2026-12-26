<#
.SYNOPSIS
  Ejecuta una orden pesada (compilar, tests, Godot) por turnos y con prioridad
  baja, para que varios agentes en paralelo no dejen el ordenador sin memoria.

.DESCRIPTION
  Hay un número fijo de turnos para todo el ordenador, sea cual sea el worktree,
  y dos colas que no se estorban: servidor (compilar C++: 1 turno con más
  trabajos en paralelo) y cliente (Godot: 2 turnos).
  Cada turno es un archivo abierto en exclusiva: si el proceso muere, el turno
  se libera solo.

.EXAMPLE
  powershell -ExecutionPolicy Bypass -File tools/turno.ps1 tools/server.ps1 test
  powershell -ExecutionPolicy Bypass -File tools/turno.ps1 tools/client.ps1 test
#>
$ErrorActionPreference = 'Stop'
if ($args.Count -lt 1) { Write-Host 'Uso: tools/turno.ps1 <script.ps1 | programa> [argumentos]'; exit 2 }
# Es del cliente si usa Godot, directamente o a través de un script.
$text = $args -join ' '
foreach ($a in $args) { if ("$a" -like '*.ps1' -and (Test-Path "$a")) { $text += ' ' + (Get-Content -Raw "$a") } }
$isClient = ($args[0] -notlike '*server.ps1') -and ($text -match 'godot|client\.ps1')
$queue = if ($isClient) { 'cliente' } else { 'servidor' }
$slotNames = if ($isClient) { 'turno-2', 'turno-3' } else { , 'turno-1' }
$dir = Join-Path $env:TEMP 'tierras-fantasma-turnos'
New-Item -ItemType Directory -Force $dir | Out-Null

# Por orden de llegada: cada uno deja un número, y solo el más antiguo puede
# coger un turno libre. El número se borra solo si el proceso muere.
$ticketName = 'cola-{0}-{1:D20}-{2}' -f $queue, [DateTime]::UtcNow.Ticks, $PID
$ticket = New-Object IO.FileStream((Join-Path $dir $ticketName), [IO.FileMode]::CreateNew, [IO.FileAccess]::ReadWrite, [IO.FileShare]::Delete, 1, [IO.FileOptions]::DeleteOnClose)
$lock = $null
$waiting = $false
try {
  while (-not $lock) {
    $first = Get-ChildItem $dir -Filter "cola-$queue-*" | Sort-Object Name | Select-Object -First 1
    if ($first -and $first.Name -eq $ticketName) {
      foreach ($slot in $slotNames) {
        if ($lock) { break }
        try { $lock = [IO.File]::Open((Join-Path $dir $slot), 'OpenOrCreate', 'ReadWrite', 'None') } catch [IO.IOException] { }
      }
    }
    if (-not $lock) {
      if (-not $waiting) { Write-Host 'Esperando turno...'; $waiting = $true }
      Start-Sleep -Seconds 1
    }
  }
} finally {
  $ticket.Dispose()
}
$code = 1
try {
  # Los procesos hijos heredan la prioridad baja.
  (Get-Process -Id $PID).PriorityClass = 'BelowNormal'
  if (-not $env:TF_BUILD_JOBS) { $env:TF_BUILD_JOBS = '6' }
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
