param()

$ErrorActionPreference = 'Stop'
Push-Location (Join-Path $PSScriptRoot '..')
try {
    & cmake --build build --config Release --target TurdPolishProcessorTest
    if ($LASTEXITCODE -ne 0) { throw 'Screenshot test build failed.' }
    & .\build\Release\TurdPolishProcessorTest.exe
    if ($LASTEXITCODE -ne 0) { throw 'Screenshot capture tests failed.' }

    $images = @{
        console = 'standalone'; gate = 'gate'; denoise = 'denoise'
        eq = 'eq'; compressor = 'compressor'; 'de-esser' = 'de-esser'; limiter = 'limiter'
        plosive = 'plosive'; 'de-click' = 'de-click'; 'dynamic-eq' = 'dynamic-eq'
        'gain-rider' = 'gain-rider'; clarity = 'clarity'; 'room-echo' = 'room-echo'
        pitch = 'pitch'; 'voice-fx' = 'voice-fx'; reverb = 'reverb'
    }
    foreach ($entry in $images.GetEnumerator()) {
        $source = "build/ui_site_$($entry.Key).png"
        if (-not (Test-Path -LiteralPath $source -PathType Leaf)) { throw "Missing capture: $source" }
        Copy-Item -LiteralPath $source -Destination "website/assets/$($entry.Value).png" -Force
    }
    $presetCapture = 'build/ui_singing.png'
    if (-not (Test-Path -LiteralPath $presetCapture -PathType Leaf)) { throw "Missing capture: $presetCapture" }
    Copy-Item -LiteralPath $presetCapture -Destination 'website/assets/presets.png' -Force

    # Keep docs/screenshots/ synchronized with the current horizontal-chain console captures.
    $docImages = @{
        console = 'standalone'; gate = 'gate'; denoise = 'denoise'
        eq = 'eq'; compressor = 'compressor'; 'de-esser' = 'de-esser'
        reverb = 'reverb'; limiter = 'limiter'
    }
    foreach ($entry in $docImages.GetEnumerator()) {
        $source = "build/ui_site_$($entry.Key).png"
        Copy-Item -LiteralPath $source -Destination "docs/screenshots/$($entry.Value).png" -Force
    }
    if (Test-Path -LiteralPath 'build/ui_Global.png' -PathType Leaf) {
        Copy-Item -LiteralPath 'build/ui_Global.png' -Destination 'docs/screenshots/global.png' -Force
    }
    if (Test-Path -LiteralPath 'build/ui_audit/session_audition_100.png' -PathType Leaf) {
        Copy-Item -LiteralPath 'build/ui_audit/session_audition_100.png' -Destination 'docs/screenshots/analyze-and-compare.png' -Force
    }
    Write-Host 'Website and docs screenshots refreshed from the current Release UI.'
}
finally { Pop-Location }
