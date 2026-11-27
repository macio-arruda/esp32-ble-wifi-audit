# Ponte serial do Windows para o container (equivalente da ponte.sh do Mac).
# Religa sozinha quando a placa é desconectada e conectada de novo.
# Uso: .\ponte.ps1 [COMx]   (sem argumento, procura a primeira porta USB serial: CP210x, CH340 ou FTDI)
param([string]$Porta = "")

function Achar {
  if ($Porta) { return $Porta }
  $d = Get-CimInstance Win32_PnPEntity |
    Where-Object { $_.Name -match '\((COM\d+)\)' -and $_.DeviceID -match '^(USB|FTDIBUS)\\' } |
    Select-Object -First 1
  if ($d -and $d.Name -match '\((COM\d+)\)') { return $Matches[1] }
  return ""
}

function Presente($com) { [System.IO.Ports.SerialPort]::GetPortNames() -contains $com }

if (-not (Get-Command uvx -ErrorAction SilentlyContinue)) {
  Write-Error "uvx não encontrado. Instale com: winget install astral-sh.uv (e abra um terminal novo)"
  exit 1
}

$proc = $null
try {
  while ($true) {
    $com = Achar
    if (-not $com -or -not (Presente $com)) { Write-Host "aguardando a placa..."; Start-Sleep 2; continue }
    Write-Host "placa em $com, ponte em rfc2217://localhost:4000"
    $proc = Start-Process uvx -NoNewWindow -PassThru -ArgumentList '--from', 'esptool==4.8.1', 'esp_rfc2217_server', '-p', '4000', $com
    # derruba e religa se o processo cair ou se a porta sumir (reconexão)
    while (-not $proc.HasExited -and (Presente $com)) { Start-Sleep 1 }
    if (-not $proc.HasExited) { taskkill /PID $proc.Id /T /F *> $null }
    Write-Host "placa desconectada, religando a ponte..."
    Start-Sleep 2
  }
} finally {
  if ($proc -and -not $proc.HasExited) { taskkill /PID $proc.Id /T /F *> $null }
}
