param([Parameter(Mandatory)][string]$Butler)

$ErrorActionPreference = 'Stop'
$target = 'shoejunk/steam-tactics:windows'
$number = $env:GLOOMTHORN_BUILD_NUMBER
if ($number -notmatch '^[1-9][0-9]*$') { throw 'Expected a numeric Gloomthorn build number' }
if (!$env:BUTLER_API_KEY) { throw 'Missing BUTLER_API_KEY in the itch-windows environment' }
$version = "build-$number"

function Get-WindowsBuild {
    $messages = & $Butler status $target --json
    if ($LASTEXITCODE) { throw "Could not read $target" }
    $result = $messages | ConvertFrom-Json | Where-Object type -eq 'result'
    $channel = $result.value.channels | Where-Object name -eq 'windows'
    if (!$channel.head) { throw "Missing build information for $target" }
    return $channel.head
}

# A retry of an old workflow must never replace a newer release.
$current = Get-WindowsBuild
if ($current.userVersion -match '^build-([0-9]+)$' -and [long]$Matches[1] -gt [long]$number) {
    Write-Host "Skipping $version because $($current.userVersion) is already on itch.io"
    return
}
if ($current.userVersion -ne $version -or $current.state -eq 'failed') {
    & $Butler push "$PSScriptRoot/../dist/client" $target --userversion $version
    if ($LASTEXITCODE) { throw "Upload of $version failed" }
}

for ($attempt = 0; $attempt -lt 60; $attempt++) {
    $head = Get-WindowsBuild
    if ($head.userVersion -eq $version) {
        if ($head.state -eq 'completed') {
            Write-Host "Verified $target $version (itch.io build #$($head.id))"
            return
        }
        if ($head.state -eq 'failed') { throw "itch.io failed to process $version" }
    }
    Start-Sleep -Seconds 10
}
throw "Timed out waiting for $target $version to finish processing"
