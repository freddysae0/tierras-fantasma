<#
.SYNOPSIS
  Genera un certificado TLS autofirmado para el authserver en local
  (docs/sistemas/23-protocolo-de-red.md, R5).

.DESCRIPTION
  Compila y ejecuta tf_devcert (Mbed TLS): clave EC P-256 y certificado para
  localhost y 127.0.0.1, válido 365 días. Deja dev-cert.pem y dev-key.pem junto
  a los ejecutables (server/build/bin, fuera de git) y dice qué poner en
  authserver.conf. Solo para desarrollo: en producción, un certificado de una CA.

.EXAMPLE
  powershell -ExecutionPolicy Bypass -File tools/dev-cert.ps1
  powershell -ExecutionPolicy Bypass -File tools/dev-cert.ps1 -Days 30
#>
param([int]$Days = 365)

$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $PSScriptRoot
$Bin = Join-Path $Root 'server\build\bin'

& (Join-Path $PSScriptRoot 'server.ps1') build
if ($LASTEXITCODE -ne 0) { throw 'Falló la compilación.' }

$Cert = Join-Path $Bin 'dev-cert.pem'
$Key = Join-Path $Bin 'dev-key.pem'
& (Join-Path $Bin 'tf_devcert.exe') $Cert $Key $Days
if ($LASTEXITCODE -ne 0) { throw 'tf_devcert no pudo generar el certificado.' }

Write-Host ''
Write-Host 'Pon esto en server/build/bin/authserver.conf para servir HTTPS:'
Write-Host '  Auth.TlsCertFile = dev-cert.pem'
Write-Host '  Auth.TlsKeyFile = dev-key.pem'
Write-Host '  Auth.AllowPlainHttp = 0'
Write-Host 'El cliente debe aceptar este certificado autofirmado solo en desarrollo.'
