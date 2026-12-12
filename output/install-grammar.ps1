# Runs only from the explicitly selected optional NSIS section. Compatible with PS 5.1.
param(
    [Parameter(Mandatory=$true)][string]$DataDir,
    [Parameter(Mandatory=$true)][string]$DownloadUrl,
    [Parameter(Mandatory=$true)][string]$ExpectedSha256,
    [Parameter(Mandatory=$true)][long]$ExpectedSize,
    [Parameter(Mandatory=$true)][string]$GrammarConfig
)
$ErrorActionPreference = 'Stop'
$stage = $null
$modelInstalled = $false
$hadModel = $false
$success = $false
function Get-WanxiangModel {
    $url = $DownloadUrl
    if (-not [string]::IsNullOrWhiteSpace($env:QIWO_GRAMMAR_MIRROR)) {
        $url = $env:QIWO_GRAMMAR_MIRROR.Trim().TrimEnd('/') + '/' + $url
    }
    # Keep the installer-pinned curl, proxy/PAC handling, CA bundle and retries.
    # Run the transfer separately so NSIS receives newline-delimited progress.
    $curl = Join-Path (Split-Path $DataDir -Parent) 'curl.exe'
    $curlArgs = @('-fsSL', '--connect-timeout', '20', '--max-time', '1800',
                  '--retry', '2', '--output', $incoming)
    $ca = Join-Path (Split-Path $DataDir -Parent) 'curl-ca-bundle.crt'
    if (Test-Path -LiteralPath $ca) { $curlArgs += @('--cacert', $ca) }
    # curl handles proxy environment variables; also honor Windows system/PAC proxy.
    if (-not ($env:HTTPS_PROXY -or $env:HTTP_PROXY -or $env:ALL_PROXY)) {
        $uri = [Uri]$url
        $systemProxy = [System.Net.WebRequest]::GetSystemWebProxy()
        if (-not $systemProxy.IsBypassed($uri)) {
            $proxyUri = $systemProxy.GetProxy($uri)
            if ($proxyUri -and $proxyUri.AbsoluteUri -ne $uri.AbsoluteUri) {
                $curlArgs += @('--proxy', $proxyUri.AbsoluteUri)
            }
        }
    }
    $job = Start-Job -ArgumentList $curl, $curlArgs, $url -ScriptBlock {
        param($exe, $options, $uri)
        & $exe @options $uri
        if ($LASTEXITCODE -ne 0) { throw "curl failed: $LASTEXITCODE" }
    }
    try {
        $totalMB = [Math]::Round($ExpectedSize / 1MB)
        Write-Output "Downloading Wanxiang grammar: 0% (0 / $totalMB MB)"
        $lastPercent = 0
        $timer = [Diagnostics.Stopwatch]::StartNew()
        while ($job.State -in 'NotStarted', 'Running') {
            Start-Sleep -Milliseconds 250
            $file = Get-Item -LiteralPath $incoming -ErrorAction SilentlyContinue
            $received = if ($file) { $file.Length } else { 0 }
            $percent = [Math]::Min(100, [Math]::Floor(100 * $received / $ExpectedSize))
            if ($percent -ge $lastPercent + 5 -or $timer.Elapsed.TotalSeconds -ge 2) {
                Write-Output ("Downloading Wanxiang grammar: {0}% ({1} / {2} MB)" -f $percent, [Math]::Round($received / 1MB), $totalMB)
                $lastPercent = $percent
                $timer.Restart()
            }
        }
        Receive-Job -Job $job -ErrorAction Stop
        if ($job.State -ne 'Completed') { throw "Download job failed" }
    } finally {
        Remove-Job -Job $job -Force
    }
    if ((Get-Item -LiteralPath $incoming).Length -ne $ExpectedSize) { throw "Grammar size mismatch" }
    Write-Output "Downloading Wanxiang grammar: 100% ($totalMB / $totalMB MB). Verifying SHA-256..."
    $actual = (Get-FileHash -LiteralPath $incoming -Algorithm SHA256).Hash
    if ($actual -ine $ExpectedSha256) { throw "Grammar SHA-256 mismatch: $actual" }
}

try {
    $name = 'wanxiang-lts-zh-hans.gram'
    $model = Join-Path $DataDir $name
    $config = Join-Path $DataDir 'qiwo_grammar.yaml'
    $stage = Join-Path $DataDir ('.qiwo-grammar.' + [Guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Path $stage | Out-Null
    $incoming = Join-Path $stage 'model'
    $backup = Join-Path $stage 'previous-model'
    $configStage = Join-Path $stage 'config'
    $hadModel = Test-Path -LiteralPath $model -PathType Leaf
    $reuse = $hadModel -and (Get-Item -LiteralPath $model).Length -eq $ExpectedSize -and
        (Get-FileHash -LiteralPath $model -Algorithm SHA256).Hash -ieq $ExpectedSha256
    if ($reuse) {
        Write-Output 'Wanxiang grammar already installed (SHA-256 verified), skipping download.'
    } else {
        Get-WanxiangModel
    }
    Copy-Item -LiteralPath $GrammarConfig -Destination $configStage
    # Enable only after a verified model is in place.
    if (-not $reuse) {
        if ($hadModel) {
            [IO.File]::Replace($incoming, $model, $backup)
        } else {
            [IO.File]::Move($incoming, $model)
        }
        $modelInstalled = $true
    }
    if (Test-Path -LiteralPath $config) {
        [IO.File]::Replace($configStage, $config, [System.Management.Automation.Language.NullString]::Value)
    } else {
        [IO.File]::Move($configStage, $config)
    }
    $success = $true
    Write-Output 'Wanxiang grammar installed and enabled.'
} catch {
    if ($modelInstalled -and -not $success) {
        Remove-Item -LiteralPath $model -Force -ErrorAction SilentlyContinue
        if ($hadModel) { Move-Item -LiteralPath $backup -Destination $model -Force }
    }
    Write-Output ('Grammar installation failed; previous configuration retained: ' + $_.Exception.Message)
} finally {
    if ($stage -and (Test-Path -LiteralPath $stage)) {
        Remove-Item -LiteralPath $stage -Recurse -Force -ErrorAction SilentlyContinue
    }
}
if ($success) { exit 0 }
exit 1
