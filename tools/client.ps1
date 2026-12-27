<#
.SYNOPSIS
  Comprueba, prueba y ejecuta el cliente Godot de Tierras Fantasma en Windows.

.EXAMPLE
  powershell -ExecutionPolicy Bypass -File tools/client.ps1 check
  powershell -ExecutionPolicy Bypass -File tools/client.ps1 test
  powershell -ExecutionPolicy Bypass -File tools/client.ps1 run -- --mock --quit-after=3
  powershell -ExecutionPolicy Bypass -File tools/client.ps1 shots capturas
  powershell -ExecutionPolicy Bypass -File tools/client.ps1 taller

.NOTES
  check y test no abren ninguna ventana. run abre el juego salvo que pases
  --headless; shots abre una ventana en el monitor principal y sin sonido.
  Antes de abrir una ventana, pregunta: el autor puede estar usando el PC.
#>
# Script simple (sin [CmdletBinding]) a propósito: así los argumentos que no
# reconoce, como --mock, llegan intactos en $args y se pasan al juego.
param(
  [string]$Command,
  [string]$Target = ''
)

$ErrorActionPreference = 'Stop'
$Rest = @($args)
if ($Command -notin @('check', 'test', 'run', 'shots', 'taller')) {
  Write-Host 'Uso: tools/client.ps1 check|test|run|shots|taller [carpeta de capturas] [-- argumentos del juego]'
  exit 2
}
$Root = Split-Path -Parent $PSScriptRoot
$Project = Join-Path $Root 'client'

function Find-Godot {
  if ($env:GODOT) { return $env:GODOT }
  $cmd = Get-Command 'godot*console*' -ErrorAction SilentlyContinue | Select-Object -First 1
  if ($cmd) { return $cmd.Source }
  # Instalado con winget: GodotEngine.GodotEngine
  $winget = Join-Path $env:LOCALAPPDATA 'Microsoft\WinGet\Packages'
  $exe = Get-ChildItem $winget -Recurse -Filter 'Godot_v4*_console.exe' -ErrorAction SilentlyContinue |
    Sort-Object Name -Descending | Select-Object -First 1
  if ($exe) { return $exe.FullName }
  throw 'No se encuentra Godot 4. Instálalo con: winget install GodotEngine.GodotEngine (o define $env:GODOT).'
}

$Godot = Find-Godot
# Lo que va detrás de "--" es para el juego.
$GameArgs = @($Rest | Where-Object { $_ -ne '--' })

switch ($Command) {
  'check' {
    # Importa los recursos y abre el proyecto sin ventana: falla si algo no carga.
    & $Godot --headless --path $Project --import
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    # "py" primero: "python" puede ser el alias de la Microsoft Store.
    $python = if (Get-Command py -ErrorAction SilentlyContinue) { 'py' } else { 'python' }
    & $python (Join-Path $Root 'tools\protocol\gen.py') --check
    exit $LASTEXITCODE
  }
  'test' {
    & $Godot --headless --path $Project -s addons/gut/gut_cmdln.gd
    exit $LASTEXITCODE
  }
  'run' {
    & $Godot --path $Project -- @GameArgs
    exit $LASTEXITCODE
  }
  'taller' {
    # Personajes, criaturas y jefes con recarga en caliente (client/dev/taller.gd).
    # Sale con 75 cuando cambia un script: se vuelve a abrir donde estaba.
    do {
      & $Godot --path $Project res://dev/taller.tscn -- --mute @GameArgs
    } while ($LASTEXITCODE -eq 75)
    exit $LASTEXITCODE
  }
  'shots' {
    $dir = if ($Target) { $Target } else { Join-Path $Project 'build\shots' }
    New-Item -ItemType Directory -Force $dir | Out-Null
    # En el monitor principal, sin sonido, sin quitar el foco y con el
    # servidor simulado. El "sin foco" va en un override.cfg temporal, porque
    # Godot no tiene una opción de línea de comandos para eso.
    Add-Type -AssemblyName System.Windows.Forms
    $screen = [System.Windows.Forms.Screen]::PrimaryScreen
    $position = "--window-position=$($screen.Bounds.Right - 1320),$($screen.Bounds.Y + 40)"
    $override = Join-Path $Project 'override.cfg'
    Set-Content -Path $override -Encoding ascii -Value "[display]`nwindow/size/no_focus=true`nwindow/size/window_width_override=1280`nwindow/size/window_height_override=720"
    try {
      # --quit-after: a safety net so a broken screen never leaves the game open.
      & $Godot --path $Project -- --mock --mute --quit-after=60 $position "--shots=$dir" @GameArgs
      $code = $LASTEXITCODE
    } finally {
      Remove-Item $override -ErrorAction SilentlyContinue
    }
    exit $code
  }
}
