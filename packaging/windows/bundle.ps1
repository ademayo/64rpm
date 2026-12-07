# SPDX-License-Identifier: MIT
param(
    [string]$Out = "dist\windows-x86_64"
)

$ErrorActionPreference = "Stop"
$Root = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$Exe = Get-ChildItem (Join-Path $Root "app\build") -Recurse -Filter rpm64-editor.exe |
    Sort-Object LastWriteTime | Select-Object -Last 1 | ForEach-Object FullName
$Engine = Join-Path $Out "engine"

if (-not $Exe) {
    throw "build the editor first (qmake + mingw32-make)"
}

Remove-Item -Recurse -Force $Out -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force -Path $Out, $Engine | Out-Null
New-Item -ItemType Directory -Force -Path `
    "$Engine\runtime\src", "$Engine\runtime\include", "$Engine\runtime\assets", `
    "$Engine\tools", "$Engine\docker", "$Engine\docs" | Out-Null

Copy-Item $Exe $Out
Copy-Item "$Root\LICENSE" $Out
Copy-Item -Recurse "$Root\packaging\licenses" $Out
if (-not (Test-Path (Join-Path $Out "licenses\THIRD-PARTY-NOTICES.txt"))) {
    throw "licenses directory missing from bundle"
}
Copy-Item "$Root\runtime\Makefile" "$Engine\runtime\"
Copy-Item "$Root\runtime\src\main.c", "$Root\runtime\src\release.h" "$Engine\runtime\src\"
Copy-Item "$Root\runtime\include\rpm64.h" "$Engine\runtime\include\"
Copy-Item "$Root\runtime\assets\font.ttf", "$Root\runtime\assets\LICENSE-FiraSans.txt" "$Engine\runtime\assets\"
Copy-Item "$Root\tools\pack.py" "$Engine\tools\"
Copy-Item "$Root\docker\Dockerfile" "$Engine\docker\"
Copy-Item "$Root\docs\PLUGIN_ABI.md", "$Root\docs\USER_GUIDE.md", "$Root\docs\PACKAGING.md", `
    "$Root\docs\BUILDING.md", "$Root\docs\PLAN.md", "$Root\docs\RELEASE_NOTES.md" "$Engine\docs\"

windeployqt --qmldir "$Root\app\qml" (Join-Path $Out "rpm64-editor.exe")

Write-Host "wrote $Out"
