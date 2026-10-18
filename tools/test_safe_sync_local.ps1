param(
  [string]$RepoRoot = (Split-Path -Parent $PSScriptRoot),
  [string]$Python = 'python',
  [ValidateSet('Win32', 'x64')][string]$Platform = 'x64'
)

# Run the real native test under a temporary standard user. Its HKCU, Rime
# directory and IPC identity are separate from the logged-in desktop account.
$ErrorActionPreference = 'Stop'
$principal = [Security.Principal.WindowsPrincipal]::new([Security.Principal.WindowsIdentity]::GetCurrent())
if (!$principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
  throw 'Run this local test launcher from an elevated PowerShell.'
}
$repo = (Resolve-Path $RepoRoot).Path
$pythonExe = (Get-Command $Python -ErrorAction Stop).Source
$id = [Guid]::NewGuid().ToString('N').Substring(0, 6)
$user = "qiwo-sync-t$id"
$reportDir = Join-Path $repo "local-test-results\$id"
New-Item -ItemType Directory -Path $reportDir -Force | Out-Null
$log = Join-Path $reportDir 'runtime.log'
$exitFile = Join-Path $reportDir 'runtime.exit'
$runner = Join-Path $reportDir 'run.cmd'
$bytes = New-Object byte[] 32
$rng = [Security.Cryptography.RandomNumberGenerator]::Create()
$rng.GetBytes($bytes)
$rng.Dispose()
$password = 'Qw!7' + [Convert]::ToBase64String($bytes)
$securePassword = ConvertTo-SecureString $password -AsPlainText -Force
$created = $false
$process = $null
$sid = $null
$testExit = 1
$keyFile = Join-Path $reportDir 'id_ed25519'
$sshDir = Join-Path $env:SystemRoot 'System32\OpenSSH'
if (!(Test-Path (Join-Path $sshDir 'ssh.exe'))) { throw 'The local launcher requires Windows OpenSSH client and server.' }
if (!('QiwoTestProfile' -as [type])) { Add-Type -TypeDefinition @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class QiwoTestProfile {
  [DllImport("userenv.dll", CharSet=CharSet.Unicode)]
  public static extern int CreateProfile(string sid, string user, StringBuilder path, uint length);
}
'@
}

try {
  $account = New-LocalUser -Name $user -Password $securePassword -Description 'Temporary Qiwo sync regression account' -AccountNeverExpires
  $created = $true
  $sid = $account.SID.Value
  $usersGroup = Get-LocalGroup -SID 'S-1-5-32-545'
  Add-LocalGroupMember -Group $usersGroup -Member $account
  $profilePath = [Text.StringBuilder]::new(260)
  $profileResult = [QiwoTestProfile]::CreateProfile($sid, $user, $profilePath, 260)
  if ($profileResult -ne 0) { throw "Creating the disposable profile failed: $profileResult" }
  $keygen = Start-Process -FilePath (Join-Path $sshDir 'ssh-keygen.exe') -ArgumentList "-q -t ed25519 -N `"`" -f `"$keyFile`" -C qiwo-disposable-test" -Wait -PassThru -NoNewWindow
  if ($keygen.ExitCode -ne 0) { throw 'Could not generate the temporary test-account key.' }
  $authorizedDir = Join-Path $profilePath.ToString() '.ssh'
  New-Item -ItemType Directory -Path $authorizedDir | Out-Null
  $authorizedFile = Join-Path $authorizedDir 'authorized_keys'
  Copy-Item "$keyFile.pub" $authorizedFile
  & icacls.exe $authorizedFile /inheritance:r /grant:r "*$($sid):F" '*S-1-5-18:F' '*S-1-5-32-544:F' /Q | Out-Null
  if ($LASTEXITCODE -ne 0) { throw 'Could not set the disposable public key permissions.' }
  & icacls.exe $repo /grant "*$($sid):(OI)(CI)M" /Q | Out-Null
  if ($LASTEXITCODE -ne 0) { throw 'Could not grant the temporary user access to the validation checkout.' }
  $batch = @"
@echo off
cd /d "$repo"
set PYTHONUTF8=1
"$pythonExe" -X utf8 tools\test_safe_sync_runtime.py --platform $Platform --disposable-local-user $user --artifacts-dir "$reportDir\artifacts" > "$log" 2>&1
set QIWO_TEST_EXIT=%ERRORLEVEL%
echo %QIWO_TEST_EXIT% > "$exitFile"
exit /b %QIWO_TEST_EXIT%
"@
  [IO.File]::WriteAllText($runner, $batch, [Text.Encoding]::ASCII)
  # A separate SSH logon owns its window station/desktop. Start-Process with
  # alternate credentials inherits an inaccessible station in SSH Session 0.
  $remoteCommand = "& cmd.exe /d /c '$($runner.Replace("'", "''"))'; exit `$LASTEXITCODE"
  $encodedCommand = [Convert]::ToBase64String([Text.Encoding]::Unicode.GetBytes($remoteCommand))
  $sshArguments = "-i `"$keyFile`" -o IdentitiesOnly=yes -o BatchMode=yes -o LogLevel=ERROR -o StrictHostKeyChecking=accept-new -o UserKnownHostsFile=`"$reportDir\known_hosts`" $user@127.0.0.1 powershell.exe -NoLogo -NoProfile -NonInteractive -EncodedCommand $encodedCommand"
  $process = Start-Process -FilePath (Join-Path $sshDir 'ssh.exe') -ArgumentList $sshArguments -RedirectStandardOutput (Join-Path $reportDir 'bootstrap.stdout') -RedirectStandardError (Join-Path $reportDir 'bootstrap.stderr') -WorkingDirectory $repo -PassThru -NoNewWindow
  Write-Output "Running native Windows sync regression as disposable account $user"
  Write-Output "Log: $log"
  $deadline = (Get-Date).AddMinutes(10)
  $nextReport = Get-Date
  while (!(Test-Path $exitFile)) {
    if ((Get-Date) -gt $deadline) { throw 'Native sync regression timed out.' }
    if ((Get-Date) -ge $nextReport) {
      $process.Refresh()
      if ($process.HasExited) {
        Get-Content (Join-Path $reportDir 'bootstrap.stderr')
        throw "Test launcher exited before writing its result: $($process.ExitCode)"
      }
      Write-Output "Test process running: $($process.Id)"
      if (Test-Path $log) { Get-Content $log -Tail 5 }
      $nextReport = (Get-Date).AddSeconds(20)
    }
    Start-Sleep -Seconds 2
  }
  $testExit = [int](Get-Content $exitFile -Raw).Trim()
  Get-Content $log
} finally {
  if ($process -and !$process.HasExited) { Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue }
  if ($created) {
    # Only processes belonging to the newly created test identity are eligible.
    Get-CimInstance Win32_Process | ForEach-Object {
      if ($_.Name -in @('cmd.exe', 'powershell.exe', 'python.exe', 'sshd.exe', 'sshd-session.exe', 'ssh-shellhost.exe', 'conhost.exe', 'QiwoServer.exe', 'QiwoDeployer.exe', 'TestWeaselIPC.exe', 'qiwo-rime-sync.exe')) {
        $owner = Invoke-CimMethod -InputObject $_ -MethodName GetOwnerSid -ErrorAction SilentlyContinue
        if ($owner.Sid -eq $sid) { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue }
      }
    }
    $profile = Get-CimInstance Win32_UserProfile -Filter "SID='$sid'"
    for ($attempt = 0; $profile -and $profile.Loaded -and $attempt -lt 5; $attempt++) {
      Start-Sleep -Seconds 1
      $profile = Get-CimInstance Win32_UserProfile -Filter "SID='$sid'"
    }
    if ($profile -and !$profile.Loaded) { $profile | Remove-CimInstance }
    elseif ($profile) { Write-Output "Windows still holds the disposable profile: $($profile.LocalPath); cleanup is deferred until it unloads." }
    Remove-LocalUser -Name $user
    & icacls.exe $repo /remove:g "*$sid" /T /Q | Out-Null
  }
  Remove-Item $keyFile,"$keyFile.pub" -ErrorAction SilentlyContinue
  [ordered]@{
    timestampUtc = [DateTime]::UtcNow.ToString('o')
    platform = $Platform
    exitCode = $testExit
    disposableAccountRemoved = !(Get-LocalUser -Name $user -ErrorAction SilentlyContinue)
    disposableProfileRemoved = !($sid -and (Get-CimInstance Win32_UserProfile -Filter "SID='$sid'"))
    log = $log
    binaries = @(Get-ChildItem (Join-Path $repo 'output') -Filter 'Qiwo*.exe' | Get-FileHash -Algorithm SHA256 | Select-Object Path, Hash)
  } | ConvertTo-Json -Depth 4 | Set-Content (Join-Path $reportDir 'result.json') -Encoding UTF8
  Write-Output "Report: $reportDir"
}
exit $testExit
