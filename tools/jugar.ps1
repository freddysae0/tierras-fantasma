<#
.SYNOPSIS
  Juega una sesion sin nadie delante y deja capturas e informe
  (docs/proceso/bucle-de-calidad.md).

.DESCRIPTION
  Monta un entorno aislado: authserver y worldserver propios (puertos 7500 y
  7501), bases de datos nuevas y ajustes del cliente aparte. No toca los
  servidores que haya abiertos ni los datos del jugador. Abre el juego en el
  monitor principal, sin sonido y sin quitar el foco.

  -Social abre dos clientes y prueba la hermandad, los titulos, las
  clasificaciones, la privacidad y los canales (client/dev/social_player.gd).
  -Multijugador abre tres clientes a la vez contra el mismo servidor: A y B,
  del Sello, y C, del Velo. Siguen un guion (verse, andar, atacarse, morir,
  volver, desconectarse) y apuntan en report.json que se cumple y que no. Dura
  unos 3 minutos. Si falta memoria, B juega sin ventana. El guion esta en
  client/dev/group_player.gd y lo demas en tools/multijugador.py.

  -Botin abre tres clientes del Sello que hacen grupo, cazan y se reparten el
  botin de todas las formas (client/dev/loot_player.gd). Dura unos 6 minutos. Al
  final cuenta los objetos en la base de datos: ni perdidos ni repetidos.

  -Viaje crea un personaje, lo deja en un muelle y toma el primer barco: habla
  con el capitan, embarca, cruza el mar y desembarca. Unos 3 minutos.

.EXAMPLE
  powershell -ExecutionPolicy Bypass -File tools/jugar.ps1
  powershell -ExecutionPolicy Bypass -File tools/jugar.ps1 -Minutos 3
  powershell -ExecutionPolicy Bypass -File tools/jugar.ps1 -Zonas
  powershell -ExecutionPolicy Bypass -File tools/jugar.ps1 -Compilar
  powershell -ExecutionPolicy Bypass -File tools/jugar.ps1 -Multijugador
  powershell -ExecutionPolicy Bypass -File tools/jugar.ps1 -Multijugador -AtaquePorProtocolo

.NOTES
  Codigo de salida: 0 si la partida termino entera y nadie se cayo; 1 si no.
  Que termine bien no significa que cumpla el criterio: hay que mirar las
  capturas y, con -Multijugador, las comprobaciones que no se cumplen.
#>
param(
  [double]$Minutos = 10,
  [string]$Personaje = 'Aldara:1:1',   # Nombre:raza:clase
  [switch]$Zonas,                      # mirada corta a las 8 zonas iniciales
  [switch]$Viaje,                      # un viaje en barco a otro continente
  [switch]$Multijugador,               # tres clientes a la vez
  [switch]$Botin,                      # tres clientes en grupo que se reparten el botin
  [switch]$Social,                     # dos clientes: hermandad, fama y privacidad
  [int]$Puerto = 7500,                 # el del login; el del mundo es el siguiente
  [switch]$AtaquePorProtocolo,         # ensayo: si el clic no ataca, se lo pide al servidor
  [switch]$Compilar,
  [switch]$SinVentana,                 # sin capturas, para comprobar la logica
  [string]$Salida = ''
)

$ErrorActionPreference = 'Stop'
if (@($Zonas, $Viaje, $Multijugador, $Social, $Botin | Where-Object { $_ }).Count -gt 1) { throw 'Elige -Zonas, -Viaje, -Multijugador, -Social o -Botin.' }
if ($Botin) { $Multijugador = $true }
if ($AtaquePorProtocolo -and -not $Multijugador) { throw '-AtaquePorProtocolo solo sirve con -Multijugador.' }
$Root = Split-Path -Parent $PSScriptRoot
$Project = Join-Path $Root 'client'
if (-not $env:TF_BUILD_DIR) { $env:TF_BUILD_DIR = Join-Path $Root 'server\out\calidad' }
if (-not $env:TF_BUILD_JOBS) { $env:TF_BUILD_JOBS = '6' }
$Bin = Join-Path $env:TF_BUILD_DIR 'bin'
$AuthPort = $Puerto
$WorldPort = $Puerto + 1

if ($Compilar -or -not (Test-Path (Join-Path $Bin 'worldserver.exe'))) {
  & (Join-Path $PSScriptRoot 'server.ps1') build
  if ($LASTEXITCODE -ne 0) { throw 'No compila el servidor.' }
}

$Godot = if ($env:GODOT) { $env:GODOT } else {
  (Get-ChildItem (Join-Path $env:LOCALAPPDATA 'Microsoft\WinGet\Packages') -Recurse -Filter 'Godot_v4*_console.exe' |
    Sort-Object Name -Descending | Select-Object -First 1).FullName
}
if (-not $Godot) { throw 'No se encuentra Godot 4 (o define $env:GODOT).' }

if (-not $Salida) { $Salida = Join-Path $Project ('build\partidas\' + (Get-Date -Format 'yyyyMMdd-HHmmss')) }
New-Item -ItemType Directory -Force $Salida | Out-Null
$Salida = (Resolve-Path $Salida).Path
# Que Godot no importe las capturas como si fueran recursos del juego.
$ignore = Join-Path $Project 'build\.gdignore'
if (Test-Path (Split-Path $ignore)) { New-Item -ItemType File -Force $ignore | Out-Null }

foreach ($port in $AuthPort, $WorldPort) {
  if ((Get-NetTCPConnection -State Listen -LocalPort $port -ErrorAction SilentlyContinue) -or
      (Get-NetUDPEndpoint -LocalPort $port -ErrorAction SilentlyContinue)) {
    throw "El puerto $port ya esta en uso: hay otra partida en marcha?"
  }
}

# Configuracion propia: la de por defecto con otros puertos y otras bases de datos.
$Server = Join-Path $Salida 'server'
New-Item -ItemType Directory -Force $Server | Out-Null
$Config = Join-Path $Root 'server\config'
$utf8 = New-Object Text.UTF8Encoding $false
function Write-ServerConfig([string]$service, [hashtable]$values) {
  $lines = [IO.File]::ReadAllLines((Join-Path $Config "$service.conf.dist"), $utf8)
  $lines = $lines | Where-Object { $key = ($_ -split '=')[0].Trim(); -not $values.ContainsKey($key) }
  foreach ($key in $values.Keys) { $lines += "$key = $($values[$key])" }
  [IO.File]::WriteAllLines((Join-Path $Server "$service.conf"), $lines, $utf8)
  Copy-Item (Join-Path $Config "$service.d") $Server -Recurse -Force
}
$db = ($Server -replace '\\', '/')
Write-ServerConfig 'authserver' @{ 'Auth.Port' = $AuthPort; 'Database.Auth' = "$db/auth.db"; 'Auth.RegistrationsPerIpPerDay' = 50;
  'Auth.HashKey' = -join ((1..64) | ForEach-Object { '{0:x}' -f (Get-Random -Maximum 16) }) }
$world = @{ 'World.Port' = $WorldPort; 'Database.Auth' = "$db/auth.db";
  'Database.Characters' = "$db/characters.db"; 'Persistence.BackupDir' = "$db/backups"; 'Console.Enabled' = 0 }
$python = if (Get-Command py -ErrorAction SilentlyContinue) { 'py' } else { 'python' }
if ($Botin) {  # las criaturas siempre sueltan algo que sortear
  & $python (Join-Path $PSScriptRoot 'partida_botin.py') (Join-Path $Server 'data')
  if ($LASTEXITCODE -ne 0) { throw 'No se han podido preparar los datos de la partida.' }
  $world['World.DataDir'] = "$db/data"
}
Write-ServerConfig 'worldserver' $world
if ($Social) {
  # Quien sale de una hermandad espera un dia para entrar en otra: aqui, 20 s.
  $rules = Join-Path $Server 'worldserver.d\s15_social.conf.dist'
  $text = [IO.File]::ReadAllText($rules, $utf8) -replace '(?m)^(Social\.Guild\.JoinCooldownSeconds\s*=\s*)\d+', '${1}20'
  [IO.File]::WriteAllText($rules, $text, $utf8)
}

# Copia de los ejecutables: asi se puede compilar mientras se juega.
Copy-Item (Join-Path $Bin 'authserver.exe'), (Join-Path $Bin 'worldserver.exe') $Server

function Start-GameServer([string]$service) {
  Start-Process (Join-Path $Server "$service.exe") -ArgumentList '--config', "`"$Server\$service.conf`"" -WorkingDirectory $Server `
    -WindowStyle Hidden -PassThru -RedirectStandardOutput (Join-Path $Salida "$service.log") -RedirectStandardError (Join-Path $Salida "$service.err.log")
}

# Los ajustes y logs del cliente van a la carpeta de la partida, no a los del jugador.
$oldAppData = $env:APPDATA
$oldPassword = $env:TF_PASSWORD
$override = Join-Path $Project 'override.cfg'
$servers = @()
$failed = $false
try {
  $servers += Start-GameServer 'authserver'
  Start-Sleep -Seconds 2
  $servers += Start-GameServer 'worldserver'
  # Hasta que el mundo tiene sus criaturas no atiende a nadie: con el ordenador
  # ocupado tarda mucho mas que en vacio.
  $worldLog = Join-Path $Salida 'worldserver.log'
  $until = (Get-Date).AddSeconds(180)
  while (-not (Select-String -Path $worldLog -SimpleMatch 'creatures.populated' -Quiet)) {
    if ($servers | Where-Object { $_.HasExited }) { break }
    if ((Get-Date) -gt $until) { throw "El worldserver no termina de cargar: mira $worldLog" }
    Start-Sleep -Milliseconds 500
  }
  foreach ($s in $servers) { if ($s.HasExited) { throw "Un servidor no ha arrancado: mira los .log de $Salida" } }

  $env:TF_PASSWORD = -join ((1..20) | ForEach-Object { '{0:x}' -f (Get-Random -Maximum 16) })
  $env:APPDATA = Join-Path $Salida 'appdata'
  New-Item -ItemType Directory -Force $env:APPDATA | Out-Null
  $common = @('--path', $Project)
  if ($SinVentana) { $common = @('--headless') + $common }
  else {
    Add-Type -AssemblyName System.Windows.Forms
    $screen = [System.Windows.Forms.Screen]::PrimaryScreen
    Set-Content -Path $override -Encoding ascii -Value "[display]`nwindow/size/no_focus=true`nwindow/size/window_width_override=1280`nwindow/size/window_height_override=720"
    $windowPosition = "--window-position=$($screen.Bounds.Right - 1320),$($screen.Bounds.Y + 40)"
  }

  $runs = @()
  if ($Multijugador -or $Social) {
    # Directo, sin el _console: asi se mide y se cierra el propio juego.
    $game = $Godot -replace '_console\.exe$', '.exe'
    if (-not (Test-Path $game)) { $game = $Godot }
    $multi = @((Join-Path $PSScriptRoot 'multijugador.py'), '--godot', $game, '--project', $Project,
      '--auth', "http://127.0.0.1:$AuthPort", '--personajes', (Join-Path $Server 'characters.db'), '--salida', $Salida)
    if ($Social) { $multi += @('--guion', 'social') }
    if ($AtaquePorProtocolo) { $multi += @('--ataque', 'protocol') }
    if ($SinVentana) { $multi += '--sin-ventana' }
    if ($Botin) { $multi += @('--guion', 'loot') }
    $ErrorActionPreference = 'Continue'
    & $python @multi
    if ($LASTEXITCODE -ne 0) { $failed = $true }
    $ErrorActionPreference = 'Stop'
  } elseif ($Zonas) {
    # Una clase permitida para cada raza, sacada de los datos del juego.
    $data = [IO.File]::ReadAllText((Join-Path $Root 'shared\data\characters.json'), $utf8) | ConvertFrom-Json
    $names = 'Aldana', 'Brunilda', 'Cordelia', 'Dorotea', 'Elvira', 'Fabiola', 'Griselda', 'Herminia'
    foreach ($race in $data.races) {
      $class = ($data.race_class_allowed | Where-Object { $_.race_id -eq $race.race_id } | Select-Object -First 1).class_id
      $runs += , @("zona-$($race.race_id)", "$($names[$race.race_id - 1]):$($race.race_id):$class", 'zone', 45)
    }
  } elseif ($Viaje) {
    $runs += , @('antes', $Personaje, 'zone', 5)
    $runs += , @('viaje', $Personaje, 'voyage', 240)
  } else {
    $runs += , @('', $Personaje, 'full', [int]($Minutos * 60))
  }

  $i = 0
  foreach ($run in $runs) {
    if ($run[2] -eq 'voyage') {
      Start-Sleep -Seconds 30  # el personaje sigue 20 s en el mundo y entonces se guarda
      & $python (Join-Path $PSScriptRoot 'al_muelle.py') (Join-Path $Root 'server\data\s17_zones\ships.json') (Join-Path $Server 'characters.db')
      if ($LASTEXITCODE -ne 0) { throw 'No se ha podido llevar el personaje al muelle.' }
    } else { $i++ }
    $out = if ($run[0]) { Join-Path $Salida $run[0] } else { $Salida }
    New-Item -ItemType Directory -Force $out | Out-Null
    $gameArgs = $common + @('--', "--auth=http://127.0.0.1:$AuthPort", '--mute', "--play=$($run[3])", "--play-out=$out",
      "--play-account=calidad$i", "--play-character=$($run[1])", "--play-mode=$($run[2])", "--quit-after=$($run[3] + 600)")
    if (-not $SinVentana) { $gameArgs += $windowPosition }
    Write-Host "Jugando $($run[1]) ($($run[3]) s)..."
    $ErrorActionPreference = 'Continue'
    & $Godot @gameArgs 2>&1 | ForEach-Object { "$_" } | Out-File (Join-Path $out 'client.log') -Encoding utf8
    $code = $LASTEXITCODE
    $ErrorActionPreference = 'Stop'
    $reportFile = Join-Path $out 'report.json'
    if ($code -ne 0 -or -not (Test-Path $reportFile)) { $failed = $true; Write-Host "  FALLO: el cliente termino con codigo $code" }
    else {
      $report = [IO.File]::ReadAllText($reportFile, $utf8) | ConvertFrom-Json
      Write-Host "  $($report.shots.Count) capturas, $($report.problems.Count) problemas al jugar, $($report.ui_problems.Count) en los textos"
    }
  }
  foreach ($s in $servers) { if ($s.HasExited) { $failed = $true; Write-Host "FALLO: se cayo un servidor (codigo $($s.ExitCode))" } }
} finally {
  $env:APPDATA = $oldAppData
  $env:TF_PASSWORD = $oldPassword
  Remove-Item $override -ErrorAction SilentlyContinue
  foreach ($s in $servers) { if ($s -and -not $s.HasExited) { Stop-Process -Id $s.Id -Force } }
}

# Lo que dicen los logs: cualquier error o aviso cuenta (Q1).
Get-ChildItem $Salida -Recurse -Filter '*.log' | Where-Object { $_.FullName -notlike '*\appdata\*' } | ForEach-Object {
  $bad = @(Select-String -Path $_.FullName -Pattern '"level":"(error|warn)"|^(SCRIPT )?ERROR|^USER ERROR|^WARNING')
  if ($bad.Count) { Write-Host "$($_.Name): $($bad.Count) errores o avisos" }
}
Write-Host "Partida en: $Salida"
exit [int]$failed
