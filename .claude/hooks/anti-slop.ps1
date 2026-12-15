param(
    [switch]$All,
    [string]$Path
)

$ErrorActionPreference = 'Stop'

function Test-Ev2gFile {
    param([string]$FilePath, [string]$Root)

    if (-not (Test-Path -LiteralPath $FilePath -PathType Leaf)) {
        return $true
    }

    if ($FilePath.StartsWith($Root, [System.StringComparison]::OrdinalIgnoreCase)) {
        $rel = $FilePath.Substring($Root.Length).TrimStart('\', '/').Replace('\', '/')
    } else {
        $rel = $FilePath.Replace('\', '/')
    }
    $content = Get-Content -LiteralPath $FilePath -Raw
    $ok = $true

    if ($rel -like 'components/ev2g_core/*') {
        if ($content -match '#include\s+[<"](esp_|driver/|freertos/|lwip/|hal/)') {
            [Console]::Error.WriteLine("HAL BOUNDARY VIOLATION in ${rel}: ev2g_core must not include ESP-IDF/FreeRTOS/lwIP headers.")
            $ok = $false
        }
        if ($content -match '\b(float|double)\b') {
            [Console]::Error.WriteLine("NUMERIC SAFETY VIOLATION in ${rel}: use integer millivolts (uint32_t) in ev2g_core, not float/double.")
            $ok = $false
        }
    }

    if ($rel -match '\.(c|h)$') {
        if ($content -match '\bGPIO\.out\b') {
            [Console]::Error.WriteLine("HARDWARE SAFETY VIOLATION in ${rel}: direct GPIO.out bit-fiddling is banned; use ev2g_hal_t / gpio_set_level.")
            $ok = $false
        }
        if ($content -match '\b(sprintf|strcpy|gets)\s*\(') {
            [Console]::Error.WriteLine("MEMORY SAFETY VIOLATION in ${rel}: unbounded C string call banned; use snprintf/memcpy with explicit bounds.")
            $ok = $false
        }
        if ($content -match 'NETCONN_NOCOPY|R"=====') {
            [Console]::Error.WriteLine("EMBEDDED HYGIENE VIOLATION in ${rel}: NETCONN_NOCOPY and inline HTML raw strings are banned.")
            $ok = $false
        }
        if ($content -match 'NOLINT|GCC diagnostic ignored') {
            [Console]::Error.WriteLine("ANTI-SLOP VIOLATION in ${rel}: warning suppressions are banned; fix the root cause.")
            $ok = $false
        }
    }

    return $ok
}

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$passed = $true

if ($All) {
    if (Test-Path (Join-Path $repoRoot 'build')) {
        Write-Output "REPO HYGIENE VIOLATION: build/ directory must not exist in source control."
        $passed = $false
    }
    foreach ($dir in @('components', 'main', 'test', 'sim')) {
        $fullDir = Join-Path $repoRoot $dir
        if (Test-Path $fullDir) {
            Get-ChildItem -Path $fullDir -Recurse -File -Include '*.c', '*.h' | ForEach-Object {
                if (-not (Test-Ev2gFile -FilePath $_.FullName -Root $repoRoot)) {
                    $passed = $false
                }
            }
        }
    }
    if (-not $passed) { exit 1 }
    Write-Output "anti-slop: all checks passed."
    exit 0
}

if ($Path) {
    $resolved = (Resolve-Path $Path).Path
    if (-not (Test-Ev2gFile -FilePath $resolved -Root $repoRoot)) { exit 2 }
    exit 0
}
