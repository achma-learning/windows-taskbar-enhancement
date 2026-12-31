# End-to-end test on a throwaway Windows machine (GitHub Actions). It installs
# the real thing and changes the real hosts file and firewall: DO NOT run it on
# a PC you use.
param([string]$Setup = 'build\AchmaTaskbar-Setup.exe')
if (-not $env:GITHUB_ACTIONS) { throw 'This test is only for a throwaway CI machine.' }
$ErrorActionPreference = 'Stop'
$script:bad = 0
$hosts = "$env:windir\System32\drivers\etc\hosts"
$dir = "${env:ProgramFiles(x86)}\Achma Taskbar"
$guard = "$dir\achma-guard.exe"
function Check($name, $ok) { if ($ok) { "ok    $name" } else { "FAIL  $name"; $script:bad++ } }
function Send($c) { (& $guard --send $c) -join '' }
function Field($r, $k) { if ($r -match " $k=(\d+)") { [int]$Matches[1] } else { -1 } }
function HostsHash { (Get-FileHash $hosts).Hash }
# "NotConfigured" means the default, True. The firewall API can only write an
# explicit value, so after a restore it reads True: same effect. False is not the same.
function FirewallState { (Get-NetFirewallProfile | Sort-Object Name | ForEach-Object { "$($_.Name)/$($_.Enabled)/$("$($_.AllowInboundRules)" -replace 'NotConfigured', 'True')" }) -join ' ' }
function FirewallSame { $n = FirewallState; if ($n -eq $f0) { $true } else { Write-Host "      now: $n"; $false } }
function Online($url) { curl.exe -s -o NUL -m 8 $url; $LASTEXITCODE -eq 0 }
function WaitFor($sec, [scriptblock]$t) { $e = (Get-Date).AddSeconds($sec); while ((Get-Date) -lt $e) { if (& $t) { return $true }; Start-Sleep -Milliseconds 500 }; $false }

$h0 = HostsHash; $f0 = FirewallState
Check "firewall state is readable: $f0" ($f0 -match "Domain/.+Private/.+Public/")
$p = Start-Process $Setup '/S' -Wait -PassThru
Check 'installer exit code' ($p.ExitCode -eq 0)
Check 'service runs, starts at boot' ((Get-Service AchmaGuard).Status -eq 'Running' -and (Get-Service AchmaGuard).StartType -eq 'Automatic')
$run = Get-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'
foreach ($n in 'AchmaPrayerTray','AchmaAIHubTray','AchmaGoogleHubTray','AchmaKeyboardTray','AchmaJailTray','AchmaCageTray') { Check "starts at login: $n" ($run.$n -like "*$dir*") }
Check 'status' ((Send 'STATUS') -match '^OK jail=0 .*keys=2 .*cage=0')
Check 'installing changed nothing' ((HostsHash) -eq $h0 -and (FirewallSame))
$acl = (Get-Acl "$env:ProgramData\AchmaGuard").Access | Where-Object { $_.IdentityReference -match 'Users' -and $_.FileSystemRights -match 'Write|Modify|Full' }
Check 'state folder not writable by users' (-not $acl)

# a normal user (what the tray icons are) may ask
$pw = "Aa1!$([guid]::NewGuid())"
$null = New-LocalUser trayuser -Password (ConvertTo-SecureString $pw -AsPlainText -Force)
Add-LocalGroupMember Users trayuser -ErrorAction SilentlyContinue
$cred = New-Object pscredential(".\trayuser", (ConvertTo-SecureString $pw -AsPlainText -Force))
$p = Start-Process $guard '--send STATUS' -Credential $cred -WorkingDirectory C:\ -Wait -PassThru
Check 'non-admin user can talk to the service' ($p.ExitCode -eq 0)

'--- jail'
Check 'rejects bad input' ((Send 'JAIL 0 a.com') -match '^ERR' -and (Send 'JAIL 99999 a.com') -match '^ERR' -and (Send 'JAIL 5 localhost,1.2.3.4') -match '^ERR' -and (Send 'NOPE') -match '^ERR')
Check 'site reachable before' (Online 'https://www.youtube.com')
$t0 = Get-Date
$r = Send 'JAIL 1 youtube.com,example.org'
Check "locked: $r" ((Field $r 'jail') -in 55..60)
Check 'youtube blocked' (-not (Online 'https://www.youtube.com'))
# blocked names either resolve to the null address or, as here, to nothing at all
$ips = try { [Net.Dns]::GetHostAddresses('www.youtube.com') | ForEach-Object { "$_" } } catch { @() }
Check "resolves to nowhere, v4 and v6 [$ips]" (-not ($ips | Where-Object { $_ -notin '0.0.0.0','::' }))
Check 'other sites still work' (Online 'https://www.wikipedia.org')
$c = Send 'CAGE INBOUND 1'
Check "cage inbound: $c" ((Field $c 'cage') -eq 1)
Check 'incoming blocked on every profile' (-not (Get-NetFirewallProfile | Where-Object { "$($_.Enabled)" -ne 'True' -or "$($_.AllowInboundRules)" -ne 'False' }))
Check 'outgoing still works' (Online 'https://www.wikipedia.org')
Check 'both end by themselves' (WaitFor 75 { $s = Send 'STATUS'; (Field $s 'jail') -eq 0 -and (Field $s 'cage') -eq 0 })
Check 'not early' (((Get-Date) - $t0).TotalSeconds -ge 58)
Check 'hosts file is byte-identical again' ((HostsHash) -eq $h0)
Check 'firewall is as before' ((FirewallSame))
Check 'youtube back' (Online 'https://www.youtube.com')

$null = Send 'JAIL 10 youtube.com'
$r = Send 'JAIL 2 example.org'
Check "cannot be shortened, sites only added: $r" ((Field $r 'jail') -gt 590 -and (Get-Content $hosts -Raw) -match 'youtube' -and (Get-Content $hosts -Raw) -match 'example\.org')
Set-Content $hosts "127.0.0.1 localhost"
Check 'puts the lock back when hosts is edited' (WaitFor 15 { (Get-Content $hosts -Raw) -match 'youtube' })
Check 'and keeps the edit' ((Get-Content $hosts -Raw) -match '127.0.0.1 localhost')
Stop-Process -Name achma-guard -Force
Check 'still blocked when the service is killed' ((Get-Content $hosts -Raw) -match 'youtube')
Check 'service comes back, still locked' (WaitFor 20 { (Field (Send 'STATUS') 'jail') -gt 500 })
& $guard --stop
Check 'stopping it by hand unblocks' ((Get-Content $hosts -Raw) -notmatch 'youtube')
Start-Service AchmaGuard
Check 'and starting it resumes the lock' (WaitFor 10 { (Get-Content $hosts -Raw) -match 'youtube' })
$r = Send 'KEY'
Check "emergency key: $r" ((Field $r 'keys') -eq 1 -and (Field $r 'release') -eq 1 -and (Field $r 'jail') -in 290..300)
Check 'extending after a key does not re-lock' ((Field (Send 'JAIL 60 youtube.com') 'jail') -le 300)

'--- cage full'
$tcp = New-Object Net.Sockets.TcpClient('example.com', 80); $tcp.ReceiveTimeout = 5000
try {
    $r = Send 'CAGE FULL 2'
    Check "cage full: $r" ((Field $r 'cage') -eq 2)
    Check 'nothing gets out (https)' (-not (Online 'https://www.wikipedia.org'))
    Check 'nothing gets out (by IP)' (-not (Online 'https://1.1.1.1'))
    $q = [Text.Encoding]::ASCII.GetBytes("GET / HTTP/1.1`r`nHost: example.com`r`nConnection: close`r`n`r`n")
    $got = 0; try { $s = $tcp.GetStream(); $s.Write($q, 0, $q.Length); $got = $s.Read((New-Object byte[] 100), 0, 100) } catch {}
    Check 'a connection opened before is cut too' ($got -eq 0)
    Check 'the service still answers while cut off' ((Field (Send 'STATUS') 'cage') -eq 2)
} finally { $r = Send 'CAGE OFF 0' }
Check 'lifted' ((Field $r 'cage') -eq 0 -and (FirewallSame) -and (WaitFor 30 { Online 'https://www.wikipedia.org' }))
Check 'no rule left' (-not (Get-NetFirewallRule -DisplayName 'Achma Faraday*' -ErrorAction SilentlyContinue))

'--- uninstall while locked and caged'
$null = Send 'CAGE INBOUND 0'
$p = Start-Process "$dir\uninstall.exe" "/S _?=$dir" -Wait -PassThru
Check 'uninstaller exit code' ($p.ExitCode -eq 0)
Check 'service gone' (-not (Get-Service AchmaGuard -ErrorAction SilentlyContinue))
Check 'sites unblocked' ((Get-Content $hosts -Raw) -notmatch 'youtube|Achma')
Check 'firewall as before' ((FirewallSame))
Check 'login entries gone' (-not (Get-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run').AchmaJailTray)
if ($script:bad) { "$script:bad FAILED"; exit 1 } else { 'all passed' }
