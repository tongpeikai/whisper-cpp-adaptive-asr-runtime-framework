param(
    [string] $BuildDir = "build-runtime-clang",
    [string] $Model = "models/for-tests-ggml-tiny.en.bin",
    [string] $Audio = "samples/jfk.wav",
    [int] $Runs = 5
)

$ErrorActionPreference = "Stop"
$PSNativeCommandUseErrorActionPreference = $false
$exe = Join-Path $BuildDir "bin/whisper-cli.exe"
if (!(Test-Path $exe)) { throw "Build whisper-cli first: $exe" }
$env:PATH = "$(Join-Path (Resolve-Path $BuildDir) 'bin');$env:PATH"
$rows = @()
for ($i = 0; $i -lt $Runs; ++$i) {
    $stderr = Join-Path $BuildDir ("adaptive-runtime-{0}.stderr" -f $i)
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $proc = Start-Process -FilePath $exe -ArgumentList @('-m', $Model, '-f', $Audio, '-nt', '-t', '2', '-np', '--runtime') -RedirectStandardError $stderr -WindowStyle Hidden -PassThru
    $peak_rss = 0
    while (!$proc.HasExited) {
        $proc.Refresh()
        if ($proc.WorkingSet64 -gt $peak_rss) { $peak_rss = $proc.WorkingSet64 }
        Start-Sleep -Milliseconds 10
    }
    $proc.Refresh()
    if ($proc.WorkingSet64 -gt $peak_rss) { $peak_rss = $proc.WorkingSet64 }
    $sw.Stop()
    $line = Get-Content $stderr | Select-String "runtime:" | Select-Object -Last 1
    $rows += [pscustomobject]@{ run = $i; wall_seconds = $sw.Elapsed.TotalSeconds; peak_rss_bytes = $peak_rss; runtime = [string]$line }
}
$out = Join-Path $BuildDir "adaptive-runtime-results.json"
$rows | ConvertTo-Json | Set-Content -Encoding UTF8 $out
Write-Output "Wrote $out"
