# Запуск публичных host-тестов чистой логики (среда native).
#
# Тесты собираются отдельной программой из test/unit и запускаются локально.
# Код прошивки в host-сборку не попадает: он зависит от Arduino и FreeRTOS.
#
# Компилятор: g++ из PATH либо портативный набор в .tools\mingw\mingw64\bin
# (система при этом не изменяется).
$ErrorActionPreference = 'Stop'

$projectRoot = Split-Path -Parent $PSScriptRoot
$binary = Join-Path $projectRoot '.pio\build\native\program.exe'

$portableMingw = Join-Path $projectRoot '.tools\mingw\mingw64\bin'
if (Test-Path -LiteralPath $portableMingw) {
    $env:PATH = "$portableMingw;$env:PATH"
} elseif (-not (Get-Command g++ -ErrorAction SilentlyContinue)) {
    Write-Error ('Не найден компилятор C++ (g++). Установите MinGW-w64/MSYS2 ' +
        'или распакуйте портативный набор в .tools\mingw (см. README.md).')
    exit 1
}

Push-Location -LiteralPath $projectRoot
try {
    # PowerShell 7 превращает stderr внешнего процесса в NativeCommandError
    # даже для обычных предупреждений g++. Start-Process сохраняет оба потока
    # текстом, поэтому проверяется только настоящий код завершения PlatformIO,
    # а предупреждения остаются видимыми оператору.
    $buildLogDirectory = Join-Path $projectRoot '.pio\build\native'
    New-Item -ItemType Directory -Force -Path $buildLogDirectory | Out-Null
    $buildOutput = Join-Path $buildLogDirectory 'host-build.stdout.log'
    $buildErrors = Join-Path $buildLogDirectory 'host-build.stderr.log'
    Remove-Item -LiteralPath $buildOutput, $buildErrors -Force -ErrorAction SilentlyContinue
    try {
        $pio = (Get-Command pio -ErrorAction Stop).Source
        $buildProcess = Start-Process -FilePath $pio -ArgumentList @('run', '--environment', 'native') `
            -WorkingDirectory $projectRoot -RedirectStandardOutput $buildOutput `
            -RedirectStandardError $buildErrors -Wait -PassThru
        if (Test-Path -LiteralPath $buildOutput) {
            Get-Content -LiteralPath $buildOutput
        }
        if (Test-Path -LiteralPath $buildErrors) {
            Get-Content -LiteralPath $buildErrors
        }
        if ($buildProcess.ExitCode -ne 0) {
            throw "Сборка host-тестов не удалась (код $($buildProcess.ExitCode))."
        }
    } finally {
        Remove-Item -LiteralPath $buildOutput, $buildErrors -Force -ErrorAction SilentlyContinue
    }
} finally {
    Pop-Location
}

if (-not (Test-Path -LiteralPath $binary)) {
    throw "Не найден исполняемый файл тестов: $binary"
}

& $binary
$testExitCode = $LASTEXITCODE

if ($testExitCode -ne 0) {
    Write-Error "Host-тесты завершились с ошибкой (код $testExitCode)."
    exit $testExitCode
}

Write-Host 'Host-тесты прошли.' -ForegroundColor Green
exit 0