$port = 8080
$htmlPath = Join-Path $PSScriptRoot "gui_control\index.html"

if (-not (Test-Path $htmlPath)) {
    Write-Host "ERROR: No se encontro $htmlPath" -ForegroundColor Red
    Read-Host "Presiona Enter para salir"
    exit 1
}

$listener = New-Object System.Net.HttpListener
$listener.Prefixes.Add("http://localhost:$port/")
try {
    $listener.Start()
} catch {
    Write-Host "El puerto $port ya esta en uso. Abriendo el panel en el navegador..." -ForegroundColor Yellow
    Start-Process "http://localhost:$port/"
    exit 0
}

Write-Host "==========================================================" -ForegroundColor Cyan
Write-Host "  SANBOT OMNI-BASE - PANEL DE CONTROL POR CABLE USB" -ForegroundColor Cyan
Write-Host "==========================================================" -ForegroundColor Cyan
Write-Host "  Abriendo navegador en: http://localhost:$port/" -ForegroundColor Green
Write-Host "  (Deja esta ventana abierta mientras manejes el robot)" -ForegroundColor Yellow
Write-Host "  Para cerrar, presiona Ctrl+C o cierra esta ventana." -ForegroundColor Gray
Write-Host ""

Start-Process "http://localhost:$port/"

try {
    while ($listener.IsListening) {
        $context = $listener.GetContext()
        $response = $context.Response
        $bytes = [System.IO.File]::ReadAllBytes($htmlPath)
        $response.ContentType = "text/html; charset=utf-8"
        $response.ContentLength64 = $bytes.Length
        $response.OutputStream.Write($bytes, 0, $bytes.Length)
        $response.OutputStream.Close()
    }
} finally {
    $listener.Stop()
}
