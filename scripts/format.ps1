# Проверка формата публичного C++-кода.
#
# clang-format берётся из PATH либо из портативного набора в
# .tools\clang-format\bin (каталог в .gitignore, система не меняется).
# Параметр -Fix применяет форматирование вместо проверки.
param(
    [switch]$Fix
)

$ErrorActionPreference = 'Stop'

$projectRoot = Split-Path -Parent $PSScriptRoot

$clangFormat = $null
$portable = Join-Path $projectRoot '.tools\clang-format\bin\clang-format.exe'
if (Test-Path -LiteralPath $portable) {
    $clangFormat = $portable
} else {
    $found = Get-Command clang-format -ErrorAction SilentlyContinue
    if ($found) {
        $clangFormat = $found.Source
    }
}

if (-not $clangFormat) {
    Write-Error ('Не найден clang-format. Установите LLVM или распакуйте портативный ' +
        'набор в .tools\clang-format (см. README.md).')
    exit 1
}

$files = @(Get-ChildItem -Recurse -File -Include '*.cpp', '*.hpp', '*.h' -Path (Join-Path $projectRoot 'src'),
    (Join-Path $projectRoot 'include'), (Join-Path $projectRoot 'test') |
        Where-Object { $_.FullName -notlike '*\lib\*' } |
        ForEach-Object { $_.FullName })

if ($files.Count -eq 0) {
    Write-Error 'Не найдено ни одного файла C++ для проверки.'
    exit 1
}

if ($Fix) {
    & $clangFormat -i $files
    if ($LASTEXITCODE -ne 0) {
        Write-Error "Форматирование завершилось с ошибкой (код $LASTEXITCODE)."
        exit $LASTEXITCODE
    }
    Write-Host "Отформатировано файлов: $($files.Count)." -ForegroundColor Green
    exit 0
}

& $clangFormat --dry-run --Werror $files
if ($LASTEXITCODE -ne 0) {
    Write-Error 'Нарушения формата. Запустите scripts\format.ps1 -Fix.'
    exit $LASTEXITCODE
}

Write-Host "Формат в порядке, проверено файлов: $($files.Count)." -ForegroundColor Green
exit 0